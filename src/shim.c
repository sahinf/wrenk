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
	shim_features |= 1u << feature;
}

static void
color_manager_supported_tf_named(void *data,
	struct wp_color_manager_v1 *manager, uint32_t tf)
{
	shim_tf |= 1u << tf;
}

static void
color_manager_supported_primaries_named(void *data,
	struct wp_color_manager_v1 *manager, uint32_t primaries)
{
	shim_primaries |= 1u << primaries;
}

static void
color_manager_done(void *data, struct wp_color_manager_v1 *manager)
{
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
	w->ready = 1;
}

static void
desc_ready2(void *data, struct wp_image_description_v1 *desc,
	uint32_t identity_hi, uint32_t identity_lo)
{
	struct desc_wait *w = data;
	w->ready = 1;
}

static void
desc_failed(void *data, struct wp_image_description_v1 *desc,
	uint32_t cause, const char *msg)
{
	struct desc_wait *w = data;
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
	struct pollfd pfd = { fd, POLLIN, 0 };
	struct timespec start, now;
	int ret, elapsed;

	while (!w->ready && !w->failed && timeout_ms > 0) {
		while (wl_display_prepare_read(display) != 0)
			wl_display_dispatch_pending(display);
		wl_display_flush(display);

		clock_gettime(CLOCK_MONOTONIC, &start);
		do {
			ret = poll(&pfd, 1, timeout_ms);
		} while (ret < 0 && errno == EINTR);
		if (ret > 0) {
			wl_display_read_events(display);
			wl_display_dispatch_pending(display);
		} else {
			wl_display_cancel_read(display);
			if (ret < 0 || errno != EINTR)
				break;
		}
		clock_gettime(CLOCK_MONOTONIC, &now);
		elapsed = (int)((now.tv_sec - start.tv_sec) * 1000 +
			(now.tv_nsec - start.tv_nsec) / 1000000);
		timeout_ms -= elapsed;
	}
	return w->ready && !w->failed;
}

struct named_tf {
	const char *name;
	uint32_t value;
};

static const struct named_tf named_tfs[] = {
	{ "bt1886", WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_BT1886 },
	{ "gamma22", WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_GAMMA22 },
	{ "gamma28", WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_GAMMA28 },
	{ "st240", WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_ST240 },
	{ "ext_linear", WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_EXT_LINEAR },
	{ "log_100", WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_LOG_100 },
	{ "log_316", WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_LOG_316 },
	{ "xvycc", WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_XVYCC },
	{ "srgb", WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_SRGB },
	{ "ext_srgb", WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_EXT_SRGB },
	{ "pq", WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_ST2084_PQ },
	{ "st2084_pq", WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_ST2084_PQ },
	{ "st428", WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_ST428 },
	{ "hlg", WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_HLG },
	{ "compound_power_2_4",
	  WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_COMPOUND_POWER_2_4 },
	{ NULL, 0 },
};

static uint32_t
named_tf_from_string(const char *name)
{
	for (const struct named_tf *p = named_tfs; p->name; p++) {
		if (strcmp(name, p->name) == 0)
			return p->value;
	}
	return 0;
}

struct named_primaries {
	const char *name;
	uint32_t value;
};

static const struct named_primaries named_primaries_table[] = {
	{ "srgb", WP_COLOR_MANAGER_V1_PRIMARIES_SRGB },
	{ "pal_m", WP_COLOR_MANAGER_V1_PRIMARIES_PAL_M },
	{ "pal", WP_COLOR_MANAGER_V1_PRIMARIES_PAL },
	{ "ntsc", WP_COLOR_MANAGER_V1_PRIMARIES_NTSC },
	{ "generic_film", WP_COLOR_MANAGER_V1_PRIMARIES_GENERIC_FILM },
	{ "bt2020", WP_COLOR_MANAGER_V1_PRIMARIES_BT2020 },
	{ "cie1931_xyz", WP_COLOR_MANAGER_V1_PRIMARIES_CIE1931_XYZ },
	{ "dci_p3", WP_COLOR_MANAGER_V1_PRIMARIES_DCI_P3 },
	{ "display_p3", WP_COLOR_MANAGER_V1_PRIMARIES_DISPLAY_P3 },
	{ "adobe_rgb", WP_COLOR_MANAGER_V1_PRIMARIES_ADOBE_RGB },
	{ NULL, 0 },
};

static uint32_t
named_primaries_from_string(const char *name)
{
	for (const struct named_primaries *p = named_primaries_table;
	     p->name; p++) {
		if (strcmp(name, p->name) == 0)
			return p->value;
	}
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

static int
parse_light_level(const char *str, uint32_t *out)
{
	char *end;
	unsigned long v;

	errno = 0;
	v = strtoul(str, &end, 10);
	if (end == str || *end != '\0' || errno == ERANGE || v > UINT32_MAX)
		return -1;
	*out = (uint32_t)v;
	return 0;
}

static struct wp_image_description_v1 *
build_description(int *out_fd)
{
	const char *primaries_env = getenv("WRENK_PRIMARIES");
	const char *tf_env = getenv("WRENK_TF");
	const char *luminances_env = getenv("WRENK_LUMINANCES");
	const char *max_cll_env = getenv("WRENK_MAX_CLL");
	const char *max_fall_env = getenv("WRENK_MAX_FALL");
	const char *icc_env = getenv("WRENK_ICC");
	struct wp_image_description_creator_icc_v1 *icc_creator;
	struct wp_image_description_creator_params_v1 *param_creator;
	struct wp_image_description_v1 *desc;
	struct stat st;
	int32_t custom_primaries[8];
	uint32_t p, tf, min, max, ref, cll, fall;
	int fd;

	*out_fd = -1;

	if (icc_env) {
		if (!(shim_features &
			    (1u << WP_COLOR_MANAGER_V1_FEATURE_ICC_V2_V4))) {
			fprintf(stderr,
				"wrenkshim: icc feature not supported\n");
			return NULL;
		}
		fd = open(icc_env, O_RDONLY | O_CLOEXEC);
		if (fd < 0) {
			fprintf(stderr,
				"wrenkshim: failed to open icc file: %s\n",
				icc_env);
			return NULL;
		}
		if (fstat(fd, &st) < 0) {
			fprintf(stderr,
				"wrenkshim: failed to stat icc file\n");
			close(fd);
			return NULL;
		}
		if (st.st_size > UINT32_MAX) {
			fprintf(stderr, "wrenkshim: icc file too large\n");
			close(fd);
			return NULL;
		}
		icc_creator = wp_color_manager_v1_create_icc_creator(shim_manager);
		wp_image_description_creator_icc_v1_set_icc_file(icc_creator,
			fd, 0, (uint32_t)st.st_size);
		desc = wp_image_description_creator_icc_v1_create(icc_creator);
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

	param_creator =
		wp_color_manager_v1_create_parametric_creator(shim_manager);

	if (strncmp(primaries_env, "custom:", 7) == 0) {
		if (!(shim_features &
			    (1u << WP_COLOR_MANAGER_V1_FEATURE_SET_PRIMARIES))) {
			fprintf(stderr,
				"wrenkshim: custom primaries not supported\n");
			wp_image_description_creator_params_v1_destroy(param_creator);
			return NULL;
		}
		if (parse_custom_primaries(primaries_env + 7, custom_primaries) != 0) {
			fprintf(stderr,
				"wrenkshim: bad custom primaries\n");
			wp_image_description_creator_params_v1_destroy(param_creator);
			return NULL;
		}
		wp_image_description_creator_params_v1_set_primaries(param_creator,
			custom_primaries[0], custom_primaries[1],
			custom_primaries[2], custom_primaries[3],
			custom_primaries[4], custom_primaries[5],
			custom_primaries[6], custom_primaries[7]);
	} else {
		p = named_primaries_from_string(primaries_env);
		if (p == 0 || !(shim_primaries & (1u << p))) {
			fprintf(stderr,
				"wrenkshim: unsupported primaries '%s'\n",
				primaries_env);
			wp_image_description_creator_params_v1_destroy(param_creator);
			return NULL;
		}
		wp_image_description_creator_params_v1_set_primaries_named(
			param_creator, p);
	}

	tf = named_tf_from_string(tf_env);
	if (tf == 0 || !(shim_tf & (1u << tf))) {
		fprintf(stderr, "wrenkshim: unsupported tf '%s'\n", tf_env);
		wp_image_description_creator_params_v1_destroy(param_creator);
		return NULL;
	}
	wp_image_description_creator_params_v1_set_tf_named(param_creator, tf);

	if (luminances_env) {
		if (!(shim_features &
			    (1u << WP_COLOR_MANAGER_V1_FEATURE_SET_LUMINANCES))) {
			fprintf(stderr,
				"wrenkshim: luminances not supported\n");
			wp_image_description_creator_params_v1_destroy(param_creator);
			return NULL;
		}
		if (parse_luminances(luminances_env, &min, &max, &ref) != 0) {
			fprintf(stderr,
				"wrenkshim: bad luminances\n");
			wp_image_description_creator_params_v1_destroy(param_creator);
			return NULL;
		}
		wp_image_description_creator_params_v1_set_luminances(param_creator,
			min, max, ref);
	}

	if (max_cll_env) {
		if (parse_light_level(max_cll_env, &cll) != 0) {
			fprintf(stderr,
				"wrenkshim: bad max cll\n");
			wp_image_description_creator_params_v1_destroy(param_creator);
			return NULL;
		}
		wp_image_description_creator_params_v1_set_max_cll(param_creator,
			cll);
	}

	if (max_fall_env) {
		if (parse_light_level(max_fall_env, &fall) != 0) {
			fprintf(stderr,
				"wrenkshim: bad max fall\n");
			wp_image_description_creator_params_v1_destroy(param_creator);
			return NULL;
		}
		wp_image_description_creator_params_v1_set_max_fall(param_creator,
			fall);
	}

	desc = wp_image_description_creator_params_v1_create(param_creator);
	return desc;
}

static void
attach_description(struct tracked_surface *ts)
{
	struct wp_image_description_v1 *desc;
	struct desc_wait w = {0};
	int fd = -1;

	if (!shim_manager)
		return;

	desc = build_description(&fd);
	if (!desc) {
		if (fd >= 0)
			close(fd);
		return;
	}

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
