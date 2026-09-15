#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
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

int
cmd_features(int argc, char **argv)
{
	struct app *app;
	uint32_t mask;
	int i;

	(void)argc;
	(void)argv;

	app = app_new();
	if (!app || app_connect(app) != 0) {
		fprintf(stderr, "Error: failed to connect\n");
		app_destroy(app);
		return 1;
	}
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

struct image_desc_query {
	const char *output_name;
	struct wp_image_description_v1 *desc;
	int ready;
	int failed;
	uint32_t cause;
	char *msg;
	int info_done;
};

static void
image_desc_ready(void *data, struct wp_image_description_v1 *desc,
	uint32_t identity)
{
	struct image_desc_query *q = data;
	(void)desc;
	(void)identity;
	q->ready = 1;
}

static void
image_desc_ready2(void *data, struct wp_image_description_v1 *desc,
	uint32_t identity_hi, uint32_t identity_lo)
{
	struct image_desc_query *q = data;
	(void)desc;
	(void)identity_hi;
	(void)identity_lo;
	q->ready = 1;
}

static void
image_desc_failed(void *data, struct wp_image_description_v1 *desc,
	uint32_t cause, const char *msg)
{
	struct image_desc_query *q = data;
	(void)desc;
	q->failed = 1;
	q->cause = cause;
	free(q->msg);
	q->msg = msg ? strdup(msg) : NULL;
}

static const struct wp_image_description_v1_listener image_desc_listener = {
	.failed = image_desc_failed,
	.ready = image_desc_ready,
	.ready2 = image_desc_ready2,
};

static void
info_done(void *data, struct wp_image_description_info_v1 *info)
{
	struct image_desc_query *q = data;
	(void)info;
	q->info_done = 1;
}

static void
info_icc_file(void *data, struct wp_image_description_info_v1 *info,
	int32_t icc, uint32_t icc_size)
{
	struct image_desc_query *q = data;
	(void)info;
	printf("%s: icc_file fd=%d size=%u\n", q->output_name, icc, icc_size);
	if (icc >= 0)
		close(icc);
}

static void
info_primaries(void *data, struct wp_image_description_info_v1 *info,
	int32_t r_x, int32_t r_y, int32_t g_x, int32_t g_y,
	int32_t b_x, int32_t b_y, int32_t w_x, int32_t w_y)
{
	struct image_desc_query *q = data;
	(void)info;
	printf("%s: primaries r=(%.6f,%.6f) g=(%.6f,%.6f) b=(%.6f,%.6f) w=(%.6f,%.6f)\n",
		q->output_name,
		r_x / 1e6, r_y / 1e6, g_x / 1e6, g_y / 1e6,
		b_x / 1e6, b_y / 1e6, w_x / 1e6, w_y / 1e6);
}

static void
info_primaries_named(void *data, struct wp_image_description_info_v1 *info,
	uint32_t primaries)
{
	struct image_desc_query *q = data;
	(void)info;
	printf("%s: primaries_named %s\n", q->output_name,
		primaries_name(primaries));
}

static void
info_tf_power(void *data, struct wp_image_description_info_v1 *info,
	uint32_t eexp)
{
	struct image_desc_query *q = data;
	(void)info;
	printf("%s: tf_power %.4f\n", q->output_name, eexp / 10000.0);
}

static void
info_tf_named(void *data, struct wp_image_description_info_v1 *info,
	uint32_t tf)
{
	struct image_desc_query *q = data;
	(void)info;
	printf("%s: tf_named %s\n", q->output_name, tf_name(tf));
}

static void
info_luminances(void *data, struct wp_image_description_info_v1 *info,
	uint32_t min_lum, uint32_t max_lum, uint32_t reference_lum)
{
	struct image_desc_query *q = data;
	(void)info;
	printf("%s: luminances min=%.4f max=%u ref=%u\n", q->output_name,
		min_lum / 10000.0, max_lum, reference_lum);
}

static void
info_target_primaries(void *data, struct wp_image_description_info_v1 *info,
	int32_t r_x, int32_t r_y, int32_t g_x, int32_t g_y,
	int32_t b_x, int32_t b_y, int32_t w_x, int32_t w_y)
{
	struct image_desc_query *q = data;
	(void)info;
	printf("%s: target_primaries r=(%.6f,%.6f) g=(%.6f,%.6f) b=(%.6f,%.6f) w=(%.6f,%.6f)\n",
		q->output_name,
		r_x / 1e6, r_y / 1e6, g_x / 1e6, g_y / 1e6,
		b_x / 1e6, b_y / 1e6, w_x / 1e6, w_y / 1e6);
}

static void
info_target_luminance(void *data, struct wp_image_description_info_v1 *info,
	uint32_t min_lum, uint32_t max_lum)
{
	struct image_desc_query *q = data;
	(void)info;
	printf("%s: target_luminance min=%.4f max=%u\n", q->output_name,
		min_lum / 10000.0, max_lum);
}

static void
info_target_max_cll(void *data, struct wp_image_description_info_v1 *info,
	uint32_t max_cll)
{
	struct image_desc_query *q = data;
	(void)info;
	printf("%s: target_max_cll %u\n", q->output_name, max_cll);
}

static void
info_target_max_fall(void *data, struct wp_image_description_info_v1 *info,
	uint32_t max_fall)
{
	struct image_desc_query *q = data;
	(void)info;
	printf("%s: target_max_fall %u\n", q->output_name, max_fall);
}

static const struct wp_image_description_info_v1_listener info_listener = {
	.done = info_done,
	.icc_file = info_icc_file,
	.primaries = info_primaries,
	.primaries_named = info_primaries_named,
	.tf_power = info_tf_power,
	.tf_named = info_tf_named,
	.luminances = info_luminances,
	.target_primaries = info_target_primaries,
	.target_luminance = info_target_luminance,
	.target_max_cll = info_target_max_cll,
	.target_max_fall = info_target_max_fall,
};

static int
query_output_image_description(struct app *app, struct output *output)
{
	struct wp_color_management_output_v1 *cm_output;
	struct image_desc_query q = {0};
	const char *name = output->name ? output->name : "<unknown>";

	cm_output = wp_color_manager_v1_get_output(app->color_manager,
		output->wl_output);

	q.output_name = name;
	q.desc = wp_color_management_output_v1_get_image_description(cm_output);
	wp_image_description_v1_add_listener(q.desc, &image_desc_listener, &q);

	int spins = 0;
	while (!q.ready && !q.failed && spins < 16) {
		wl_display_roundtrip(app->display);
		spins++;
	}

	if (q.failed) {
		fprintf(stderr, "Error: %s: image description failed: %s: %s\n",
			name, cause_name(q.cause),
			q.msg ? q.msg : "");
		wp_image_description_v1_destroy(q.desc);
		wp_color_management_output_v1_destroy(cm_output);
		return 1;
	}
	if (!q.ready) {
		fprintf(stderr, "Error: %s: image description not ready\n", name);
		wp_image_description_v1_destroy(q.desc);
		wp_color_management_output_v1_destroy(cm_output);
		return 1;
	}

	printf("%s: image description ready\n", name);

	struct wp_image_description_info_v1 *info;
	info = wp_image_description_v1_get_information(q.desc);
	wp_image_description_info_v1_add_listener(info, &info_listener, &q);

	spins = 0;
	while (!q.info_done && spins < 16) {
		wl_display_roundtrip(app->display);
		spins++;
	}

	free(q.msg);
	wp_image_description_v1_destroy(q.desc);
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
	if (output_arg && strcmp(output_arg, "*") == 0)
		all = 1;

	app = app_new();
	if (!app || app_connect(app) != 0) {
		fprintf(stderr, "Error: failed to connect\n");
		app_destroy(app);
		return 1;
	}
	app_roundtrip(app);
	app_roundtrip(app);

	if (!app->color_manager) {
		fprintf(stderr, "Error: color manager not available\n");
		app_destroy(app);
		return 1;
	}

	int found = 0;
	wl_list_for_each(output, &app->outputs, link) {
		if (!all && output_arg) {
			if (!output->name || strcmp(output->name, output_arg) != 0)
				continue;
		}
		found = 1;
		if (query_output_image_description(app, output) != 0)
			errors = 1;
	}
	if (!found && output_arg) {
		fprintf(stderr, "Error: output '%s' not found\n", output_arg);
		app_destroy(app);
		return 1;
	}

	app_destroy(app);
	return errors ? 1 : 0;
}

int
cmd_test(int argc, char **argv)
{
	(void)argc;
	(void)argv;
	fprintf(stderr, "Error: test: not implemented yet\n");
	return 1;
}
