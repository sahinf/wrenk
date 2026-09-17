#define _GNU_SOURCE
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <poll.h>
#include <time.h>
#include <sys/stat.h>
#include <dlfcn.h>
#include <wayland-client.h>
#include <wayland-client-core.h>
#include <wayland-util.h>

#include "color-management-v1-client-protocol.h"

static struct wl_display *(*real_display_connect)(const char *name);
static struct wl_display *(*real_display_connect_to_fd)(int fd);
static struct wl_proxy *(*real_proxy_marshal_array_flags)(struct wl_proxy *proxy,
	uint32_t opcode, const struct wl_interface *interface,
	uint32_t version, uint32_t flags, union wl_argument *args);

static struct wl_display *shim_display;
static struct wp_color_manager_v1 *shim_manager;
static int shim_manager_done;
static uint32_t shim_features;
static uint32_t shim_tf;
static uint32_t shim_primaries;

struct tracked_surface {
	struct wl_surface *surface;
	struct wp_color_management_surface_v1 *cm_surface;
	int tagged;
	struct wl_list link;
};

static struct tracked_surface *find_tracked_surface(struct wl_surface *surface);

static struct wl_list tracked_surfaces;
static int initialized;

static struct tracked_surface *
find_tracked_surface(struct wl_surface *surface)
{
	struct tracked_surface *ts;
	wl_list_for_each(ts, &tracked_surfaces, link) {
		if (ts->surface == surface)
			return ts;
	}
	return NULL;
}

static void
ensure_initialized(void)
{
	if (initialized)
		return;
	wl_list_init(&tracked_surfaces);
	real_display_connect = dlsym(RTLD_NEXT, "wl_display_connect");
	real_display_connect_to_fd = dlsym(RTLD_NEXT, "wl_display_connect_to_fd");
	real_proxy_marshal_array_flags = dlsym(RTLD_NEXT,
		"wl_proxy_marshal_array_flags");
	initialized = 1;
}

static void
color_manager_supported_feature(void *data,
	struct wp_color_manager_v1 *manager, uint32_t feature)
{
	(void)data;
	(void)manager;
	shim_features |= 1u << feature;
}

static void
color_manager_supported_tf_named(void *data,
	struct wp_color_manager_v1 *manager, uint32_t tf)
{
	(void)data;
	(void)manager;
	shim_tf |= 1u << tf;
}

static void
color_manager_supported_primaries_named(void *data,
	struct wp_color_manager_v1 *manager, uint32_t primaries)
{
	(void)data;
	(void)manager;
	shim_primaries |= 1u << primaries;
}

static void
color_manager_done(void *data, struct wp_color_manager_v1 *manager)
{
	(void)data;
	(void)manager;
	shim_manager_done = 1;
}

static const struct wp_color_manager_v1_listener color_manager_listener = {
	.supported_feature = color_manager_supported_feature,
	.supported_tf_named = color_manager_supported_tf_named,
	.supported_primaries_named = color_manager_supported_primaries_named,
	.done = color_manager_done,
};

static void
registry_global(void *data, struct wl_registry *registry, uint32_t name,
	const char *interface, uint32_t version)
{
	(void)data;
	if (strcmp(interface, wp_color_manager_v1_interface.name) == 0) {
		shim_manager = wl_registry_bind(registry, name,
			&wp_color_manager_v1_interface,
			version < 3 ? version : 3);
		wp_color_manager_v1_add_listener(shim_manager,
			&color_manager_listener, NULL);
	}
}

static void
registry_global_remove(void *data, struct wl_registry *registry,
	uint32_t name)
{
	(void)data;
	(void)registry;
	(void)name;
}

static const struct wl_registry_listener registry_listener = {
	.global = registry_global,
	.global_remove = registry_global_remove,
};

static void
setup_color_manager(struct wl_display *display)
{
	struct wl_registry *registry = wl_display_get_registry(display);
	if (!registry)
		return;
	wl_registry_add_listener(registry, &registry_listener, NULL);
	wl_display_roundtrip(display);
	wl_display_roundtrip(display);
	wl_registry_destroy(registry);
}

struct wl_display *
wl_display_connect(const char *name)
{
	ensure_initialized();
	struct wl_display *display = real_display_connect(name);
	if (!display)
		return NULL;
	shim_display = display;
	setup_color_manager(display);
	return display;
}

struct wl_display *
wl_display_connect_to_fd(int fd)
{
	ensure_initialized();
	struct wl_display *display = real_display_connect_to_fd(fd);
	if (!display)
		return NULL;
	shim_display = display;
	setup_color_manager(display);
	return display;
}

struct desc_wait {
	int ready;
	int failed;
	uint32_t cause;
	char *msg;
};

static void
desc_ready(void *data, struct wp_image_description_v1 *desc,
	uint32_t identity)
{
	struct desc_wait *w = data;
	(void)desc;
	(void)identity;
	w->ready = 1;
}

static void
desc_ready2(void *data, struct wp_image_description_v1 *desc,
	uint32_t identity_hi, uint32_t identity_lo)
{
	struct desc_wait *w = data;
	(void)desc;
	(void)identity_hi;
	(void)identity_lo;
	w->ready = 1;
}

static void
desc_failed(void *data, struct wp_image_description_v1 *desc,
	uint32_t cause, const char *msg)
{
	struct desc_wait *w = data;
	(void)desc;
	w->failed = 1;
	w->cause = cause;
	free(w->msg);
	w->msg = msg ? strdup(msg) : NULL;
}

static const struct wp_image_description_v1_listener desc_listener = {
	.failed = desc_failed,
	.ready = desc_ready,
	.ready2 = desc_ready2,
};

static int
image_desc_wait(struct wl_display *display, struct desc_wait *w,
	int timeout_ms)
{
	int fd = wl_display_get_fd(display);

	while (!w->ready && !w->failed && timeout_ms > 0) {
		while (wl_display_prepare_read(display) != 0)
			wl_display_dispatch_pending(display);
		wl_display_flush(display);

		struct pollfd pfd = { fd, POLLIN, 0 };
		struct timespec start, now;
		clock_gettime(CLOCK_MONOTONIC, &start);
		int ret = poll(&pfd, 1, timeout_ms);
		if (ret > 0) {
			wl_display_read_events(display);
			wl_display_dispatch_pending(display);
		} else {
			wl_display_cancel_read(display);
			if (ret == 0)
				break;
			if (errno != EINTR)
				break;
		}
		clock_gettime(CLOCK_MONOTONIC, &now);
		int elapsed = (int)((now.tv_sec - start.tv_sec) * 1000 +
			(now.tv_nsec - start.tv_nsec) / 1000000);
		timeout_ms -= elapsed;
	}
	return w->ready;
}

static uint32_t
named_tf_from_string(const char *name)
{
	if (strcmp(name, "bt1886") == 0)
		return WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_BT1886;
	if (strcmp(name, "gamma22") == 0)
		return WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_GAMMA22;
	if (strcmp(name, "gamma28") == 0)
		return WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_GAMMA28;
	if (strcmp(name, "st240") == 0)
		return WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_ST240;
	if (strcmp(name, "ext_linear") == 0)
		return WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_EXT_LINEAR;
	if (strcmp(name, "log_100") == 0)
		return WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_LOG_100;
	if (strcmp(name, "log_316") == 0)
		return WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_LOG_316;
	if (strcmp(name, "xvycc") == 0)
		return WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_XVYCC;
	if (strcmp(name, "srgb") == 0)
		return WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_SRGB;
	if (strcmp(name, "ext_srgb") == 0)
		return WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_EXT_SRGB;
	if (strcmp(name, "pq") == 0 || strcmp(name, "st2084_pq") == 0)
		return WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_ST2084_PQ;
	if (strcmp(name, "st428") == 0)
		return WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_ST428;
	if (strcmp(name, "hlg") == 0)
		return WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_HLG;
	if (strcmp(name, "compound_power_2_4") == 0)
		return WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_COMPOUND_POWER_2_4;
	return 0;
}

static uint32_t
named_primaries_from_string(const char *name)
{
	if (strcmp(name, "srgb") == 0)
		return WP_COLOR_MANAGER_V1_PRIMARIES_SRGB;
	if (strcmp(name, "pal_m") == 0)
		return WP_COLOR_MANAGER_V1_PRIMARIES_PAL_M;
	if (strcmp(name, "pal") == 0)
		return WP_COLOR_MANAGER_V1_PRIMARIES_PAL;
	if (strcmp(name, "ntsc") == 0)
		return WP_COLOR_MANAGER_V1_PRIMARIES_NTSC;
	if (strcmp(name, "generic_film") == 0)
		return WP_COLOR_MANAGER_V1_PRIMARIES_GENERIC_FILM;
	if (strcmp(name, "bt2020") == 0)
		return WP_COLOR_MANAGER_V1_PRIMARIES_BT2020;
	if (strcmp(name, "cie1931_xyz") == 0)
		return WP_COLOR_MANAGER_V1_PRIMARIES_CIE1931_XYZ;
	if (strcmp(name, "dci_p3") == 0)
		return WP_COLOR_MANAGER_V1_PRIMARIES_DCI_P3;
	if (strcmp(name, "display_p3") == 0)
		return WP_COLOR_MANAGER_V1_PRIMARIES_DISPLAY_P3;
	if (strcmp(name, "adobe_rgb") == 0)
		return WP_COLOR_MANAGER_V1_PRIMARIES_ADOBE_RGB;
	return 0;
}

static int
parse_custom_primaries(const char *str, int32_t out[8])
{
	char *end;
	int i;
	for (i = 0; i < 8; i++) {
		while (*str == ' ' || *str == ',')
			str++;
		if (*str == '\0')
			return -1;
		double v = strtod(str, &end);
		if (end == str)
			return -1;
		out[i] = (int32_t)(v * 1e6 + 0.5);
		str = end;
	}
	return 0;
}

static int
parse_luminances(const char *str, uint32_t *min, uint32_t *max,
	uint32_t *ref)
{
	char *end;
	double v;

	v = strtod(str, &end);
	if (end == str)
		return -1;
	*min = (uint32_t)(v * 10000.0 + 0.5);
	str = end;
	if (*str == ',')
		str++;

	v = strtod(str, &end);
	if (end == str)
		return -1;
	*max = (uint32_t)(v + 0.5);
	str = end;
	if (*str == ',')
		str++;

	v = strtod(str, &end);
	if (end == str)
		return -1;
	*ref = (uint32_t)(v + 0.5);
	return 0;
}

static struct wp_image_description_v1 *
build_description(int *out_fd)
{
	const char *primaries_env = getenv("WRENK_PRIMARIES");
	const char *tf_env = getenv("WRENK_TF");
	const char *luminances_env = getenv("WRENK_LUMINANCES");
	const char *icc_env = getenv("WRENK_ICC");

	*out_fd = -1;

	if (icc_env) {
		if (!(shim_features &
			    (1u << WP_COLOR_MANAGER_V1_FEATURE_ICC_V2_V4))) {
			fprintf(stderr,
				"wrenkshim: icc feature not supported\n");
			return NULL;
		}
		int fd = open(icc_env, O_RDONLY | O_CLOEXEC);
		if (fd < 0) {
			fprintf(stderr,
				"wrenkshim: failed to open icc file: %s\n",
				icc_env);
			return NULL;
		}
		struct stat st;
		if (fstat(fd, &st) < 0) {
			fprintf(stderr,
				"wrenkshim: failed to stat icc file\n");
			close(fd);
			return NULL;
		}
		struct wp_image_description_creator_icc_v1 *creator =
			wp_color_manager_v1_create_icc_creator(shim_manager);
		wp_image_description_creator_icc_v1_set_icc_file(creator,
			fd, 0, (uint32_t)st.st_size);
		struct wp_image_description_v1 *desc;
		desc = wp_image_description_creator_icc_v1_create(creator);
		*out_fd = fd;
		return desc;
	}

	if (!primaries_env || !tf_env) {
		fprintf(stderr,
			"wrenkshim: neither icc nor primaries+tf given\n");
		return NULL;
	}

	if (!(shim_features &
		    (1u << WP_COLOR_MANAGER_V1_FEATURE_PARAMETRIC))) {
		fprintf(stderr,
			"wrenkshim: parametric feature not supported\n");
		return NULL;
	}

	struct wp_image_description_creator_params_v1 *creator =
		wp_color_manager_v1_create_parametric_creator(shim_manager);

	if (strncmp(primaries_env, "custom:", 7) == 0) {
		if (!(shim_features &
			    (1u << WP_COLOR_MANAGER_V1_FEATURE_SET_PRIMARIES))) {
			fprintf(stderr,
				"wrenkshim: custom primaries not supported\n");
			wp_image_description_creator_params_v1_destroy(creator);
			return NULL;
		}
		int32_t p[8];
		if (parse_custom_primaries(primaries_env + 7, p) != 0) {
			fprintf(stderr,
				"wrenkshim: bad custom primaries\n");
			wp_image_description_creator_params_v1_destroy(creator);
			return NULL;
		}
		wp_image_description_creator_params_v1_set_primaries(creator,
			p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7]);
	} else {
		uint32_t p = named_primaries_from_string(primaries_env);
		if (p == 0 || !(shim_primaries & (1u << p))) {
			fprintf(stderr,
				"wrenkshim: unsupported primaries '%s'\n",
				primaries_env);
			wp_image_description_creator_params_v1_destroy(creator);
			return NULL;
		}
		wp_image_description_creator_params_v1_set_primaries_named(
			creator, p);
	}

	uint32_t tf = named_tf_from_string(tf_env);
	if (tf == 0 || !(shim_tf & (1u << tf))) {
		fprintf(stderr, "wrenkshim: unsupported tf '%s'\n", tf_env);
		wp_image_description_creator_params_v1_destroy(creator);
		return NULL;
	}
	wp_image_description_creator_params_v1_set_tf_named(creator, tf);

	if (luminances_env) {
		if (!(shim_features &
			    (1u << WP_COLOR_MANAGER_V1_FEATURE_SET_LUMINANCES))) {
			fprintf(stderr,
				"wrenkshim: luminances not supported\n");
			wp_image_description_creator_params_v1_destroy(creator);
			return NULL;
		}
		uint32_t min, max, ref;
		if (parse_luminances(luminances_env, &min, &max, &ref) != 0) {
			fprintf(stderr,
				"wrenkshim: bad luminances\n");
			wp_image_description_creator_params_v1_destroy(creator);
			return NULL;
		}
		wp_image_description_creator_params_v1_set_luminances(creator,
			min, max, ref);
	}

	struct wp_image_description_v1 *desc;
	desc = wp_image_description_creator_params_v1_create(creator);
	return desc;
}

static void
attach_description(struct tracked_surface *ts)
{
	int fd = -1;

	if (!shim_manager)
		return;

	struct wp_image_description_v1 *desc = build_description(&fd);
	if (!desc) {
		if (fd >= 0)
			close(fd);
		return;
	}

	struct desc_wait w = {0};
	wp_image_description_v1_add_listener(desc, &desc_listener, &w);
	if (!image_desc_wait(shim_display, &w, 1000)) {
		if (w.failed) {
			fprintf(stderr,
				"wrenkshim: image description failed\n");
		} else {
			fprintf(stderr,
				"wrenkshim: image description timed out\n");
		}
		wp_image_description_v1_destroy(desc);
		free(w.msg);
		if (fd >= 0)
			close(fd);
		return;
	}
	free(w.msg);

	if (!ts->cm_surface) {
		ts->cm_surface = wp_color_manager_v1_get_surface(
			shim_manager, ts->surface);
	}
	wp_color_management_surface_v1_set_image_description(
		ts->cm_surface, desc,
		WP_COLOR_MANAGER_V1_RENDER_INTENT_PERCEPTUAL);
	wp_image_description_v1_destroy(desc);
	if (fd >= 0)
		close(fd);
}

struct wl_proxy *
wl_proxy_marshal_array_flags(struct wl_proxy *proxy, uint32_t opcode,
	const struct wl_interface *interface, uint32_t version,
	uint32_t flags, union wl_argument *args)
{
	ensure_initialized();

	if (!real_proxy_marshal_array_flags)
		return NULL;

	if (proxy &&
		    strcmp(wl_proxy_get_class(proxy), "wl_compositor") == 0 &&
		    opcode == WL_COMPOSITOR_CREATE_SURFACE) {
		struct wl_proxy *surface = real_proxy_marshal_array_flags(
			proxy, opcode, interface, version, flags, args);
		if (surface) {
			struct tracked_surface *ts = calloc(1, sizeof(*ts));
			ts->surface = (struct wl_surface *)surface;
			wl_list_insert(&tracked_surfaces, &ts->link);
		}
		return surface;
	}

	if (proxy &&
		    strcmp(wl_proxy_get_class(proxy), "wl_surface") == 0 &&
		    opcode == WL_SURFACE_COMMIT) {
		struct tracked_surface *ts = find_tracked_surface(
			(struct wl_surface *)proxy);
		if (ts && !ts->tagged) {
			attach_description(ts);
			ts->tagged = 1;
		}
	}

	return real_proxy_marshal_array_flags(proxy, opcode, interface,
		version, flags, args);
}
