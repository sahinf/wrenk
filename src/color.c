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
#include "color.h"
#include "registry.h"
#include "output.h"

#include "color-management-v1-client-protocol.h"

static const char *
render_intent_name(uint32_t intent)
{
	switch (intent) {
	case WP_COLOR_MANAGER_V1_RENDER_INTENT_PERCEPTUAL:
		return "perceptual";
	case WP_COLOR_MANAGER_V1_RENDER_INTENT_RELATIVE:
		return "relative";
	case WP_COLOR_MANAGER_V1_RENDER_INTENT_SATURATION:
		return "saturation";
	case WP_COLOR_MANAGER_V1_RENDER_INTENT_ABSOLUTE:
		return "absolute";
	case WP_COLOR_MANAGER_V1_RENDER_INTENT_RELATIVE_BPC:
		return "relative_bpc";
	case WP_COLOR_MANAGER_V1_RENDER_INTENT_ABSOLUTE_NO_ADAPTATION:
		return "absolute_no_adaptation";
	}
	return "unknown";
}

static const char *
feature_name(uint32_t feature)
{
	switch (feature) {
	case WP_COLOR_MANAGER_V1_FEATURE_ICC_V2_V4:
		return "icc_v2_v4";
	case WP_COLOR_MANAGER_V1_FEATURE_PARAMETRIC:
		return "parametric";
	case WP_COLOR_MANAGER_V1_FEATURE_SET_PRIMARIES:
		return "set_primaries";
	case WP_COLOR_MANAGER_V1_FEATURE_SET_TF_POWER:
		return "set_tf_power";
	case WP_COLOR_MANAGER_V1_FEATURE_SET_LUMINANCES:
		return "set_luminances";
	case WP_COLOR_MANAGER_V1_FEATURE_SET_MASTERING_DISPLAY_PRIMARIES:
		return "set_mastering_display_primaries";
	case WP_COLOR_MANAGER_V1_FEATURE_EXTENDED_TARGET_VOLUME:
		return "extended_target_volume";
	case WP_COLOR_MANAGER_V1_FEATURE_WINDOWS_SCRGB:
		return "windows_scrgb";
	case WP_COLOR_MANAGER_V1_FEATURE_WINDOWS_BT2100:
		return "windows_bt2100";
	}
	return "unknown";
}

static const char *
tf_name(uint32_t tf)
{
	switch (tf) {
	case WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_BT1886:
		return "bt1886";
	case WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_GAMMA22:
		return "gamma22";
	case WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_GAMMA28:
		return "gamma28";
	case WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_ST240:
		return "st240";
	case WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_EXT_LINEAR:
		return "ext_linear";
	case WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_LOG_100:
		return "log_100";
	case WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_LOG_316:
		return "log_316";
	case WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_XVYCC:
		return "xvycc";
	case WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_SRGB:
		return "srgb";
	case WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_EXT_SRGB:
		return "ext_srgb";
	case WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_ST2084_PQ:
		return "st2084_pq";
	case WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_ST428:
		return "st428";
	case WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_HLG:
		return "hlg";
	case WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_COMPOUND_POWER_2_4:
		return "compound_power_2_4";
	}
	return "unknown";
}

static const char *
primaries_name(uint32_t primaries)
{
	switch (primaries) {
	case WP_COLOR_MANAGER_V1_PRIMARIES_SRGB:
		return "srgb";
	case WP_COLOR_MANAGER_V1_PRIMARIES_PAL_M:
		return "pal_m";
	case WP_COLOR_MANAGER_V1_PRIMARIES_PAL:
		return "pal";
	case WP_COLOR_MANAGER_V1_PRIMARIES_NTSC:
		return "ntsc";
	case WP_COLOR_MANAGER_V1_PRIMARIES_GENERIC_FILM:
		return "generic_film";
	case WP_COLOR_MANAGER_V1_PRIMARIES_BT2020:
		return "bt2020";
	case WP_COLOR_MANAGER_V1_PRIMARIES_CIE1931_XYZ:
		return "cie1931_xyz";
	case WP_COLOR_MANAGER_V1_PRIMARIES_DCI_P3:
		return "dci_p3";
	case WP_COLOR_MANAGER_V1_PRIMARIES_DISPLAY_P3:
		return "display_p3";
	case WP_COLOR_MANAGER_V1_PRIMARIES_ADOBE_RGB:
		return "adobe_rgb";
	}
	return "unknown";
}

static const char *
cause_name(uint32_t cause)
{
	switch (cause) {
	case WP_IMAGE_DESCRIPTION_V1_CAUSE_LOW_VERSION:
		return "low_version";
	case WP_IMAGE_DESCRIPTION_V1_CAUSE_UNSUPPORTED:
		return "unsupported";
	case WP_IMAGE_DESCRIPTION_V1_CAUSE_OPERATING_SYSTEM:
		return "operating_system";
	case WP_IMAGE_DESCRIPTION_V1_CAUSE_NO_OUTPUT:
		return "no_output";
	}
	return "unknown";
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
dispatch_once(struct app *app, int timeout_ms)
{
	int fd = wl_display_get_fd(app->display);
	struct pollfd pfd = { fd, POLLIN, 0 };
	int ret;

	while (wl_display_prepare_read(app->display) != 0) {
		if (wl_display_dispatch_pending(app->display) < 0)
			return -1;
	}
	if (wl_display_flush(app->display) < 0) {
		wl_display_cancel_read(app->display);
		return -1;
	}
	do {
		ret = poll(&pfd, 1, timeout_ms);
	} while (ret < 0 && errno == EINTR);
	if (ret < 0) {
		wl_display_cancel_read(app->display);
		return -1;
	}
	if (ret == 0) {
		wl_display_cancel_read(app->display);
		return 0;
	}
	if (wl_display_read_events(app->display) < 0)
		return -1;
	if (wl_display_dispatch_pending(app->display) < 0)
		return -1;
	return 1;
}

static int
elapsed_ms(const struct timespec *start, const struct timespec *now)
{
	return (int)((now->tv_sec - start->tv_sec) * 1000 +
		(now->tv_nsec - start->tv_nsec) / 1000000);
}

static int
wait_for_event(struct app *app, int *ready, int *failed, int timeout_ms)
{
	struct timespec start, now;
	int remaining = timeout_ms;
	int ret;

	clock_gettime(CLOCK_MONOTONIC, &start);
	while (!*ready && !(failed && *failed)) {
		ret = dispatch_once(app, remaining);
		if (ret <= 0)
			break;
		clock_gettime(CLOCK_MONOTONIC, &now);
		remaining -= elapsed_ms(&start, &now);
		if (remaining <= 0)
			break;
	}
	return *ready && !(failed && *failed);
}

static void
print_failed_desc(const char *where, struct desc_wait *w)
{
	fprintf(stderr, "Error: %s: image description failed: %s: %s\n",
		where, cause_name(w->cause), w->msg ? w->msg : "");
}

struct icc_wait {
	int done;
	int has_icc;
};

static void
icc_done(void *data, struct wp_image_description_info_v1 *info)
{
	struct icc_wait *w = data;
	w->done = 1;
}

static void
icc_file(void *data, struct wp_image_description_info_v1 *info,
	int32_t icc, uint32_t icc_size)
{
	struct icc_wait *w = data;
	char buf[8192];
	ssize_t n;

	while ((n = read(icc, buf, sizeof(buf))) > 0) {
		if (write(STDOUT_FILENO, buf, (size_t)n) != n)
			break;
	}
	close(icc);
	w->has_icc = 1;
}

static const struct wp_image_description_info_v1_listener icc_listener = {
	.done = icc_done,
	.icc_file = icc_file,
};

static int
wait_icc(struct app *app, struct icc_wait *w)
{
	return wait_for_event(app, &w->done, NULL, 2000);
}

int
cmd_icc(int argc, char **argv)
{
	struct app *app;
	struct output *output;
	struct wp_color_management_output_v1 *cm_output;
	struct wp_image_description_v1 *desc;
	struct wp_image_description_info_v1 *info;
	struct desc_wait w = {0};
	struct icc_wait icc_w = {0};
	const char *name;

	if (argc < 2) {
		fprintf(stderr, "Error: usage: icc OUTPUT\n");
		return 1;
	}

	app = app_connect_new();
	if (!app)
		return 1;
	app_roundtrip(app);
	app_roundtrip(app);

	if (!app->color_manager) {
		fprintf(stderr, "Error: color manager not available\n");
		app_destroy(app);
		return 1;
	}

	output = output_find_by_name(app, argv[1]);
	if (!output) {
		fprintf(stderr, "Error: output '%s' not found\n", argv[1]);
		app_destroy(app);
		return 1;
	}
	name = output->name ? output->name : argv[1];

	cm_output = wp_color_manager_v1_get_output(app->color_manager,
		output->wl_output);
	desc = wp_color_management_output_v1_get_image_description(cm_output);
	wp_image_description_v1_add_listener(desc, &desc_listener, &w);

	if (!wait_for_event(app, &w.ready, &w.failed, 2000)) {
		if (w.failed)
			print_failed_desc(name, &w);
		else
			fprintf(stderr, "Error: %s: image description not ready\n",
				name);
		free(w.msg);
		wp_image_description_v1_destroy(desc);
		wp_color_management_output_v1_destroy(cm_output);
		app_destroy(app);
		return 1;
	}
	free(w.msg);

	info = wp_image_description_v1_get_information(desc);
	wp_image_description_info_v1_add_listener(info, &icc_listener, &icc_w);
	wait_icc(app, &icc_w);

	wp_image_description_v1_destroy(desc);
	wp_color_management_output_v1_destroy(cm_output);

	if (!icc_w.has_icc) {
		fprintf(stderr, "Error: %s: no ICC profile in image description\n",
			argv[1]);
		app_destroy(app);
		return 1;
	}

	app_destroy(app);
	return 0;
}

int
cmd_features(int argc, char **argv)
{
	struct app *app;
	uint32_t mask;
	int i;

	app = app_connect_new();
	if (!app)
		return 1;
	app_roundtrip(app);
	if (!app->color_manager) {
		fprintf(stderr, "Error: color manager not available\n");
		app_destroy(app);
		return 1;
	}
	if (!app->color_done)
		app_roundtrip(app);

	printf("render intents:");
	for (i = 0; i < 32; i++) {
		mask = 1u << i;
		if (app->supported_intents & mask)
			printf(" %s", render_intent_name(i));
	}
	printf("\n");

	printf("features:");
	for (i = 0; i < 32; i++) {
		mask = 1u << i;
		if (app->supported_features & mask)
			printf(" %s", feature_name(i));
	}
	printf("\n");

	printf("transfer functions:");
	for (i = 1; i < 32; i++) {
		mask = 1u << i;
		if (app->supported_tf & mask)
			printf(" %s", tf_name(i));
	}
	printf("\n");

	printf("primaries:");
	for (i = 1; i < 32; i++) {
		mask = 1u << i;
		if (app->supported_primaries & mask)
			printf(" %s", primaries_name(i));
	}
	printf("\n");

	app_destroy(app);
	return 0;
}

struct info_ctx {
	const char *output_name;
	int done;
};

static void
info_done_cb(void *data, struct wp_image_description_info_v1 *info)
{
	struct info_ctx *ctx = data;
	ctx->done = 1;
}

static void
info_icc_file_cb(void *data, struct wp_image_description_info_v1 *info,
	int32_t icc, uint32_t icc_size)
{
	struct info_ctx *ctx = data;
	printf("%s: icc_file fd=%d size=%u\n", ctx->output_name, icc, icc_size);
	if (icc >= 0)
		close(icc);
}

static void
info_primaries_cb(void *data, struct wp_image_description_info_v1 *info,
	int32_t r_x, int32_t r_y, int32_t g_x, int32_t g_y,
	int32_t b_x, int32_t b_y, int32_t w_x, int32_t w_y)
{
	struct info_ctx *ctx = data;
	printf("%s: primaries r=(%.6f,%.6f) g=(%.6f,%.6f) b=(%.6f,%.6f) w=(%.6f,%.6f)\n",
		ctx->output_name,
		r_x / 1e6, r_y / 1e6, g_x / 1e6, g_y / 1e6,
		b_x / 1e6, b_y / 1e6, w_x / 1e6, w_y / 1e6);
}

static void
info_primaries_named_cb(void *data,
	struct wp_image_description_info_v1 *info, uint32_t primaries)
{
	struct info_ctx *ctx = data;
	printf("%s: primaries_named %s\n", ctx->output_name,
		primaries_name(primaries));
}

static void
info_tf_power_cb(void *data, struct wp_image_description_info_v1 *info,
	uint32_t eexp)
{
	struct info_ctx *ctx = data;
	printf("%s: tf_power %.4f\n", ctx->output_name, eexp / 10000.0);
}

static void
info_tf_named_cb(void *data, struct wp_image_description_info_v1 *info,
	uint32_t tf)
{
	struct info_ctx *ctx = data;
	printf("%s: tf_named %s\n", ctx->output_name, tf_name(tf));
}

static void
info_luminances_cb(void *data, struct wp_image_description_info_v1 *info,
	uint32_t min_lum, uint32_t max_lum, uint32_t reference_lum)
{
	struct info_ctx *ctx = data;
	printf("%s: luminances min=%.4f max=%u ref=%u\n", ctx->output_name,
		min_lum / 10000.0, max_lum, reference_lum);
}

static void
info_target_primaries_cb(void *data,
	struct wp_image_description_info_v1 *info,
	int32_t r_x, int32_t r_y, int32_t g_x, int32_t g_y,
	int32_t b_x, int32_t b_y, int32_t w_x, int32_t w_y)
{
	struct info_ctx *ctx = data;
	printf("%s: target_primaries r=(%.6f,%.6f) g=(%.6f,%.6f) b=(%.6f,%.6f) w=(%.6f,%.6f)\n",
		ctx->output_name,
		r_x / 1e6, r_y / 1e6, g_x / 1e6, g_y / 1e6,
		b_x / 1e6, b_y / 1e6, w_x / 1e6, w_y / 1e6);
}

static void
info_target_luminance_cb(void *data,
	struct wp_image_description_info_v1 *info,
	uint32_t min_lum, uint32_t max_lum)
{
	struct info_ctx *ctx = data;
	printf("%s: target_luminance min=%.4f max=%u\n", ctx->output_name,
		min_lum / 10000.0, max_lum);
}

static void
info_target_max_cll_cb(void *data, struct wp_image_description_info_v1 *info,
	uint32_t max_cll)
{
	struct info_ctx *ctx = data;
	printf("%s: target_max_cll %u\n", ctx->output_name, max_cll);
}

static void
info_target_max_fall_cb(void *data, struct wp_image_description_info_v1 *info,
	uint32_t max_fall)
{
	struct info_ctx *ctx = data;
	printf("%s: target_max_fall %u\n", ctx->output_name, max_fall);
}

static const struct wp_image_description_info_v1_listener info_listener = {
	.done = info_done_cb,
	.icc_file = info_icc_file_cb,
	.primaries = info_primaries_cb,
	.primaries_named = info_primaries_named_cb,
	.tf_power = info_tf_power_cb,
	.tf_named = info_tf_named_cb,
	.luminances = info_luminances_cb,
	.target_primaries = info_target_primaries_cb,
	.target_luminance = info_target_luminance_cb,
	.target_max_cll = info_target_max_cll_cb,
	.target_max_fall = info_target_max_fall_cb,
};

static int
query_output_image_description(struct app *app, struct output *output)
{
	struct wp_color_management_output_v1 *cm_output;
	struct wp_image_description_v1 *desc;
	struct wp_image_description_info_v1 *info;
	struct desc_wait w = {0};
	struct info_ctx ctx = {0};
	const char *name = output->name ? output->name : "<unknown>";

	cm_output = wp_color_manager_v1_get_output(app->color_manager,
		output->wl_output);

	ctx.output_name = name;
	desc = wp_color_management_output_v1_get_image_description(cm_output);
	wp_image_description_v1_add_listener(desc, &desc_listener, &w);

	if (!wait_for_event(app, &w.ready, &w.failed, 2000)) {
		if (w.failed)
			print_failed_desc(name, &w);
		else
			fprintf(stderr, "Error: %s: image description not ready\n",
				name);
		free(w.msg);
		wp_image_description_v1_destroy(desc);
		wp_color_management_output_v1_destroy(cm_output);
		return 1;
	}
	free(w.msg);

	info = wp_image_description_v1_get_information(desc);
	wp_image_description_info_v1_add_listener(info, &info_listener, &ctx);
	wait_for_event(app, &ctx.done, NULL, 2000);

	wp_image_description_v1_destroy(desc);
	wp_color_management_output_v1_destroy(cm_output);
	return 0;
}

int
cmd_info(int argc, char **argv)
{
	struct app *app;
	struct output *output;
	const char *output_arg = NULL;
	int all = 0;
	int errors = 0;

	if (argc >= 2)
		output_arg = argv[1];
	if (!output_arg || strcmp(output_arg, "*") == 0)
		all = 1;

	app = app_connect_new();
	if (!app)
		return 1;
	app_roundtrip(app);
	app_roundtrip(app);

	if (!app->color_manager) {
		fprintf(stderr, "Error: color manager not available\n");
		app_destroy(app);
		return 1;
	}

	if (!all) {
		output = output_find_by_name(app, output_arg);
		if (!output) {
			fprintf(stderr, "Error: output '%s' not found\n", output_arg);
			app_destroy(app);
			return 1;
		}
		errors = query_output_image_description(app, output);
		app_destroy(app);
		return errors ? 1 : 0;
	}

	wl_list_for_each(output, &app->outputs, link) {
		if (query_output_image_description(app, output) != 0)
			errors = 1;
	}

	app_destroy(app);
	return errors ? 1 : 0;
}

struct info_wait {
	int done;
};

static void
test_info_done(void *data, struct wp_image_description_info_v1 *info)
{
	struct info_wait *w = data;
	w->done = 1;
}

static const struct wp_image_description_info_v1_listener info_listener_test = {
	.done = test_info_done,
};

static void
print_result(const char *name, int pass)
{
	const char *result;
	if (pass < 0)
		result = "SKIP";
	else if (pass)
		result = "PASS";
	else
		result = "FAIL";
	printf("%s: %s\n", result, name);
}

static struct wp_image_description_v1 *
create_parametric_desc(struct app *app, int32_t *custom_primaries,
	uint32_t named_primaries, uint32_t tf, int has_lum,
	uint32_t min_lum, uint32_t max_lum, uint32_t ref_lum)
{
	struct wp_image_description_creator_params_v1 *creator;

	creator = wp_color_manager_v1_create_parametric_creator(app->color_manager);
	if (custom_primaries) {
		wp_image_description_creator_params_v1_set_primaries(creator,
			custom_primaries[0], custom_primaries[1],
			custom_primaries[2], custom_primaries[3],
			custom_primaries[4], custom_primaries[5],
			custom_primaries[6], custom_primaries[7]);
	} else {
		wp_image_description_creator_params_v1_set_primaries_named(
			creator, named_primaries);
	}
	wp_image_description_creator_params_v1_set_tf_named(creator, tf);
	if (has_lum) {
		wp_image_description_creator_params_v1_set_luminances(creator,
			min_lum, max_lum, ref_lum);
	}
	return wp_image_description_creator_params_v1_create(creator);
}

static int
desc_ready_generic(struct app *app, struct wp_image_description_v1 *desc)
{
	struct desc_wait w = {0};
	wp_image_description_v1_add_listener(desc, &desc_listener, &w);
	int ok = wait_for_event(app, &w.ready, &w.failed, 2000);
	free(w.msg);
	return ok;
}

static int
test_output_info(struct app *app)
{
	struct output *output;
	int ok = 1;

	wl_list_for_each(output, &app->outputs, link) {
		struct wp_color_management_output_v1 *cm_output;
		struct wp_image_description_v1 *desc;
		struct desc_wait d = {0};
		struct wp_image_description_info_v1 *info;
		struct info_wait w = {0};

		cm_output = wp_color_manager_v1_get_output(app->color_manager,
			output->wl_output);
		desc = wp_color_management_output_v1_get_image_description(cm_output);
		wp_image_description_v1_add_listener(desc, &desc_listener, &d);
		if (!wait_for_event(app, &d.ready, &d.failed, 2000) || d.failed) {
			print_result("output info ready", 0);
			ok = 0;
			free(d.msg);
			wp_image_description_v1_destroy(desc);
			wp_color_management_output_v1_destroy(cm_output);
			continue;
		}
		free(d.msg);

		info = wp_image_description_v1_get_information(desc);
		wp_image_description_info_v1_add_listener(info, &info_listener_test,
			&w);
		wait_for_event(app, &w.done, NULL, 2000);
		print_result("output info done", w.done);
		if (!w.done)
			ok = 0;
		wp_image_description_v1_destroy(desc);
		wp_color_management_output_v1_destroy(cm_output);
	}
	return ok;
}

static int
test_named_primaries(struct app *app)
{
	int ok = 1;

	for (int i = 1; i < 32; i++) {
		uint32_t mask = 1u << i;
		struct wp_image_description_v1 *desc;
		char name[64];
		int pass;

		if (!(app->supported_primaries & mask))
			continue;
		desc = create_parametric_desc(app, NULL, i,
			WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_GAMMA22, 0, 0, 0, 0);
		snprintf(name, sizeof(name), "named primaries %s", primaries_name(i));
		pass = desc_ready_generic(app, desc);
		print_result(name, pass);
		if (!pass)
			ok = 0;
		wp_image_description_v1_destroy(desc);
	}
	return ok;
}

static int
test_named_tf(struct app *app)
{
	int ok = 1;

	for (int i = 1; i < 32; i++) {
		uint32_t mask = 1u << i;
		struct wp_image_description_v1 *desc;
		char name[64];
		int pass;

		if (!(app->supported_tf & mask))
			continue;
		desc = create_parametric_desc(app, NULL,
			WP_COLOR_MANAGER_V1_PRIMARIES_SRGB, i, 0, 0, 0, 0);
		snprintf(name, sizeof(name), "named tf %s", tf_name(i));
		pass = desc_ready_generic(app, desc);
		print_result(name, pass);
		if (!pass)
			ok = 0;
		wp_image_description_v1_destroy(desc);
	}
	return ok;
}

static int
test_custom_primaries(struct app *app)
{
	int32_t d65[8] = {
		640000, 330000,
		300000, 600000,
		150000, 60000,
		312700, 329000,
	};
	int32_t illum_a[8] = {
		640000, 330000,
		300000, 600000,
		150000, 60000,
		447570, 407450,
	};
	struct wp_image_description_v1 *desc;
	int pass, pass2;

	if (!(app->supported_features &
		    (1u << WP_COLOR_MANAGER_V1_FEATURE_SET_PRIMARIES))) {
		print_result("custom primaries D65", -1);
		print_result("custom primaries A", -1);
		return 1;
	}

	desc = create_parametric_desc(app, d65, 0,
		WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_GAMMA22, 0, 0, 0, 0);
	pass = desc_ready_generic(app, desc);
	print_result("custom primaries D65", pass);
	wp_image_description_v1_destroy(desc);

	desc = create_parametric_desc(app, illum_a, 0,
		WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_GAMMA22, 0, 0, 0, 0);
	pass2 = desc_ready_generic(app, desc);
	print_result("custom primaries Illuminant A", pass2);
	wp_image_description_v1_destroy(desc);

	return pass && pass2;
}

static int
test_luminances(struct app *app)
{
	struct wp_image_description_v1 *desc;
	int pass;

	if (!(app->supported_features &
		    (1u << WP_COLOR_MANAGER_V1_FEATURE_SET_LUMINANCES))) {
		print_result("valid luminances", -1);
		return 1;
	}
	desc = create_parametric_desc(
		app, NULL, WP_COLOR_MANAGER_V1_PRIMARIES_SRGB,
		WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_GAMMA22, 1,
		2000, 80, 80);
	pass = desc_ready_generic(app, desc);
	print_result("valid luminances", pass);
	wp_image_description_v1_destroy(desc);
	return pass;
}

static int
test_mastering(struct app *app)
{
	struct wp_image_description_creator_params_v1 *creator;
	int32_t mastering[8] = {
		340000, 160000,
		132500, 345000,
		75000, 3000,
		312700, 329000,
	};
	struct wp_image_description_v1 *desc;
	int pass;

	if (!(app->supported_features &
		    (1u << WP_COLOR_MANAGER_V1_FEATURE_SET_MASTERING_DISPLAY_PRIMARIES))) {
		print_result("mastering display primaries", -1);
		return 1;
	}
	creator = wp_color_manager_v1_create_parametric_creator(app->color_manager);
	wp_image_description_creator_params_v1_set_primaries_named(creator,
		WP_COLOR_MANAGER_V1_PRIMARIES_BT2020);
	wp_image_description_creator_params_v1_set_tf_named(creator,
		WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_ST2084_PQ);
	wp_image_description_creator_params_v1_set_mastering_display_primaries(
		creator, mastering[0], mastering[1], mastering[2], mastering[3],
		mastering[4], mastering[5], mastering[6], mastering[7]);
	wp_image_description_creator_params_v1_set_mastering_luminance(
		creator, 5, 1000);
	desc = wp_image_description_creator_params_v1_create(creator);
	pass = desc_ready_generic(app, desc);
	print_result("mastering display primaries", pass);
	wp_image_description_v1_destroy(desc);
	return pass;
}

static int
test_cll_fall(struct app *app)
{
	struct wp_image_description_creator_params_v1 *creator;
	struct wp_image_description_v1 *desc;
	int pass;

	creator = wp_color_manager_v1_create_parametric_creator(app->color_manager);
	wp_image_description_creator_params_v1_set_primaries_named(creator,
		WP_COLOR_MANAGER_V1_PRIMARIES_BT2020);
	wp_image_description_creator_params_v1_set_tf_named(creator,
		WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_ST2084_PQ);
	wp_image_description_creator_params_v1_set_max_cll(creator, 1000);
	wp_image_description_creator_params_v1_set_max_fall(creator, 500);
	desc = wp_image_description_creator_params_v1_create(creator);
	pass = desc_ready_generic(app, desc);
	print_result("valid max_cll/max_fall", pass);
	wp_image_description_v1_destroy(desc);
	return pass;
}

static int
test_surface_feedback(struct app *app)
{
	struct wl_surface *surface;
	struct wp_color_management_surface_feedback_v1 *feedback;
	struct wp_image_description_v1 *desc;
	struct desc_wait d = {0};
	int pass;

	if (!app->compositor) {
		print_result("surface feedback", 0);
		return 0;
	}
	surface = wl_compositor_create_surface(app->compositor);
	feedback = wp_color_manager_v1_get_surface_feedback(app->color_manager,
		surface);
	desc = wp_color_management_surface_feedback_v1_get_preferred(feedback);
	wp_image_description_v1_add_listener(desc, &desc_listener, &d);
	pass = wait_for_event(app, &d.ready, &d.failed, 2000);
	print_result("surface feedback preferred", pass);
	free(d.msg);
	wp_image_description_v1_destroy(desc);
	wp_color_management_surface_feedback_v1_destroy(feedback);
	wl_surface_destroy(surface);
	return pass;
}

static int
test_icc(struct app *app)
{
	const char *path = getenv("WRENK_TEST_ICC");
	struct stat st;
	int fd;
	struct wp_image_description_creator_icc_v1 *creator;
	struct wp_image_description_v1 *desc;
	int pass;

	if (!(app->supported_features &
		    (1u << WP_COLOR_MANAGER_V1_FEATURE_ICC_V2_V4))) {
		print_result("icc description", -1);
		return 1;
	}
	if (!path) {
		print_result("icc description", -1);
		return 1;
	}
	fd = open(path, O_RDONLY | O_CLOEXEC);
	if (fd < 0) {
		print_result("icc description", 0);
		return 0;
	}
	if (fstat(fd, &st) < 0) {
		close(fd);
		print_result("icc description", 0);
		return 0;
	}
	creator = wp_color_manager_v1_create_icc_creator(app->color_manager);
	wp_image_description_creator_icc_v1_set_icc_file(creator, fd, 0,
		(uint32_t)st.st_size);
	desc = wp_image_description_creator_icc_v1_create(creator);
	close(fd);
	pass = desc_ready_generic(app, desc);
	print_result("icc description", pass);
	wp_image_description_v1_destroy(desc);
	return pass;
}

static struct app *
connect_test_app(void)
{
	struct app *app = app_new();
	if (!app || app_connect(app) != 0) {
		app_destroy(app);
		return NULL;
	}
	app_roundtrip(app);
	app_roundtrip(app);
	if (!app->color_manager) {
		app_destroy(app);
		return NULL;
	}
	return app;
}

/* Fresh connection per test: a protocol error kills the connection. */
static int
test_invalid_luminance(void)
{
	struct app *app = connect_test_app();
	struct wp_image_description_v1 *desc;
	struct desc_wait d = {0};
	uint32_t err;
	int pass;

	if (!app)
		return 0;
	if (!(app->supported_features &
		    (1u << WP_COLOR_MANAGER_V1_FEATURE_SET_LUMINANCES))) {
		print_result("invalid luminance ref<=min", -1);
		app_destroy(app);
		return 1;
	}
	desc = create_parametric_desc(
		app, NULL, WP_COLOR_MANAGER_V1_PRIMARIES_SRGB,
		WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_GAMMA22, 1,
		2000, 80, 0);
	wp_image_description_v1_add_listener(desc, &desc_listener, &d);
	wait_for_event(app, &d.ready, &d.failed, 2000);
	err = wl_display_get_protocol_error(app->display, NULL, NULL);
	pass = err != 0;
	print_result("invalid luminance ref<=min", pass);
	free(d.msg);
	wp_image_description_v1_destroy(desc);
	app_destroy(app);
	return pass;
}

static int
test_invalid_cll_fall(void)
{
	struct app *app = connect_test_app();
	struct wp_image_description_creator_params_v1 *creator;
	struct wp_image_description_v1 *desc;
	struct desc_wait d = {0};
	uint32_t err;
	int pass;

	if (!app)
		return 0;
	creator = wp_color_manager_v1_create_parametric_creator(app->color_manager);
	wp_image_description_creator_params_v1_set_primaries_named(creator,
		WP_COLOR_MANAGER_V1_PRIMARIES_BT2020);
	wp_image_description_creator_params_v1_set_tf_named(creator,
		WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_ST2084_PQ);
	wp_image_description_creator_params_v1_set_max_cll(creator, 500);
	wp_image_description_creator_params_v1_set_max_fall(creator, 1000);
	desc = wp_image_description_creator_params_v1_create(creator);
	wp_image_description_v1_add_listener(desc, &desc_listener, &d);
	wait_for_event(app, &d.ready, &d.failed, 2000);
	err = wl_display_get_protocol_error(app->display, NULL, NULL);
	pass = err != 0;
	print_result("invalid max_cll<max_fall", pass);
	free(d.msg);
	wp_image_description_v1_destroy(desc);
	app_destroy(app);
	return pass;
}

int
cmd_test(int argc, char **argv)
{
	struct app *app;
	int all_ok = 1;

	app = app_connect_new();
	if (!app)
		return 1;
	app_roundtrip(app);
	app_roundtrip(app);

	if (!app->color_manager) {
		fprintf(stderr, "Error: color manager not available\n");
		app_destroy(app);
		return 1;
	}

	if (!test_output_info(app))
		all_ok = 0;
	if (!test_named_primaries(app))
		all_ok = 0;
	if (!test_named_tf(app))
		all_ok = 0;
	if (!test_custom_primaries(app))
		all_ok = 0;
	if (!test_luminances(app))
		all_ok = 0;
	if (!test_mastering(app))
		all_ok = 0;
	if (!test_cll_fall(app))
		all_ok = 0;
	if (!test_surface_feedback(app))
		all_ok = 0;
	if (!test_icc(app))
		all_ok = 0;
	app_destroy(app);

	if (!test_invalid_cll_fall())
		all_ok = 0;
	if (!test_invalid_luminance())
		all_ok = 0;
	return all_ok ? 0 : 1;
}
