#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <fcntl.h>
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

struct icc_wait {
	int done;
	int has_icc;
};

static void
icc_info_done(void *data, struct wp_image_description_info_v1 *info)
{
	struct icc_wait *w = data;
	(void)info;
	w->done = 1;
}

static void
icc_info_icc_file(void *data, struct wp_image_description_info_v1 *info,
	int32_t icc, uint32_t icc_size)
{
	struct icc_wait *w = data;
	(void)info;
	(void)icc_size;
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
	.done = icc_info_done,
	.icc_file = icc_info_icc_file,
};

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

int
cmd_icc(int argc, char **argv)
{
	struct app *app;
	struct output *output;
	struct image_desc_query q = {0};
	struct wp_color_management_output_v1 *cm_output;
	struct wp_image_description_info_v1 *info;
	struct icc_wait w = {0};
	int spins;

	if (argc < 2) {
		fprintf(stderr, "Error: usage: icc OUTPUT\n");
		return 1;
	}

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

	output = output_find_by_name(app, argv[1]);
	if (!output) {
		fprintf(stderr, "Error: output '%s' not found\n", argv[1]);
		app_destroy(app);
		return 1;
	}

	cm_output = wp_color_manager_v1_get_output(app->color_manager,
		output->wl_output);
	q.desc = wp_color_management_output_v1_get_image_description(cm_output);
	q.output_name = output->name ? output->name : argv[1];
	wp_image_description_v1_add_listener(q.desc, &image_desc_listener, &q);

	spins = 0;
	while (!q.ready && !q.failed && spins < 16) {
		wl_display_roundtrip(app->display);
		spins++;
	}
	if (q.failed) {
		fprintf(stderr, "Error: %s: image description failed: %s: %s\n",
			q.output_name, cause_name(q.cause),
			q.msg ? q.msg : "");
		free(q.msg);
		wp_image_description_v1_destroy(q.desc);
		wp_color_management_output_v1_destroy(cm_output);
		app_destroy(app);
		return 1;
	}
	if (!q.ready) {
		fprintf(stderr, "Error: %s: image description not ready\n",
			q.output_name);
		wp_image_description_v1_destroy(q.desc);
		wp_color_management_output_v1_destroy(cm_output);
		app_destroy(app);
		return 1;
	}
	free(q.msg);

	info = wp_image_description_v1_get_information(q.desc);
	wp_image_description_info_v1_add_listener(info, &icc_listener, &w);

	spins = 0;
	while (!w.done && spins < 16) {
		wl_display_roundtrip(app->display);
		spins++;
	}

	wp_image_description_v1_destroy(q.desc);
	wp_color_management_output_v1_destroy(cm_output);

	if (!w.has_icc) {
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

struct test_desc {
	int ready;
	int failed;
	uint32_t cause;
	char *msg;
};

static void
test_desc_ready(void *data, struct wp_image_description_v1 *desc,
	uint32_t identity)
{
	struct test_desc *d = data;
	(void)desc;
	(void)identity;
	d->ready = 1;
}

static void
test_desc_ready2(void *data, struct wp_image_description_v1 *desc,
	uint32_t identity_hi, uint32_t identity_lo)
{
	struct test_desc *d = data;
	(void)desc;
	(void)identity_hi;
	(void)identity_lo;
	d->ready = 1;
}

static void
test_desc_failed(void *data, struct wp_image_description_v1 *desc,
	uint32_t cause, const char *msg)
{
	struct test_desc *d = data;
	(void)desc;
	d->failed = 1;
	d->cause = cause;
	free(d->msg);
	d->msg = msg ? strdup(msg) : NULL;
}

static const struct wp_image_description_v1_listener test_desc_listener = {
	.failed = test_desc_failed,
	.ready = test_desc_ready,
	.ready2 = test_desc_ready2,
};

static int
wait_test_desc(struct app *app, struct test_desc *d)
{
	int spins = 0;
	while (!d->ready && !d->failed && spins < 16) {
		if (wl_display_roundtrip(app->display) < 0)
			break;
		spins++;
	}
	return d->ready && !d->failed;
}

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
test_desc_ready_generic(struct app *app, struct wp_image_description_v1 *desc)
{
	struct test_desc d = {0};
	wp_image_description_v1_add_listener(desc, &test_desc_listener, &d);
	int ok = wait_test_desc(app, &d);
	free(d.msg);
	return ok;
}

struct info_wait {
	int done;
};

static void
test_info_done(void *data, struct wp_image_description_info_v1 *info)
{
	struct info_wait *w = data;
	(void)info;
	w->done = 1;
}

static const struct wp_image_description_info_v1_listener info_listener_test = {
	.done = test_info_done,
};

static int
test_output_info(struct app *app)
{
	struct output *output;
	int ok = 1;
	wl_list_for_each(output, &app->outputs, link) {
		struct wp_color_management_output_v1 *cm_output;
		struct wp_image_description_v1 *desc;
		struct test_desc d = {0};
		struct wp_image_description_info_v1 *info;
		struct info_wait w = {0};

		cm_output = wp_color_manager_v1_get_output(app->color_manager,
			output->wl_output);
		desc = wp_color_management_output_v1_get_image_description(cm_output);
		wp_image_description_v1_add_listener(desc, &test_desc_listener, &d);
		if (!wait_test_desc(app, &d) || d.failed) {
			print_result("output info ready", 0);
			ok = 0;
			free(d.msg);
			wp_image_description_v1_destroy(desc);
			wp_color_management_output_v1_destroy(cm_output);
			continue;
		}
		free(d.msg);
		info = wp_image_description_v1_get_information(desc);
		wp_image_description_info_v1_add_listener(info, &info_listener_test, &w);
		wl_display_roundtrip(app->display);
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
		if (!(app->supported_primaries & mask))
			continue;
		struct wp_image_description_v1 *desc = create_parametric_desc(
			app, NULL, i,
			WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_GAMMA22, 0, 0, 0, 0);
		char name[64];
		snprintf(name, sizeof(name), "named primaries %s", primaries_name(i));
		int pass = test_desc_ready_generic(app, desc);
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
		if (!(app->supported_tf & mask))
			continue;
		struct wp_image_description_v1 *desc = create_parametric_desc(
			app, NULL,
			WP_COLOR_MANAGER_V1_PRIMARIES_SRGB, i, 0, 0, 0, 0);
		char name[64];
		snprintf(name, sizeof(name), "named tf %s", tf_name(i));
		int pass = test_desc_ready_generic(app, desc);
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
	if (!(app->supported_features &
		    (1u << WP_COLOR_MANAGER_V1_FEATURE_SET_PRIMARIES))) {
		print_result("custom primaries D65", -1);
		print_result("custom primaries A", -1);
		return 1;
	}

	int32_t d65[8] = {
		640000, 330000,
		300000, 600000,
		150000, 60000,
		312700, 329000,
	};
	struct wp_image_description_v1 *desc = create_parametric_desc(
		app, d65, 0,
		WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_GAMMA22, 0, 0, 0, 0);
	int pass = test_desc_ready_generic(app, desc);
	print_result("custom primaries D65", pass);
	wp_image_description_v1_destroy(desc);

	int32_t illum_a[8] = {
		640000, 330000,
		300000, 600000,
		150000, 60000,
		447570, 407450,
	};
	desc = create_parametric_desc(app, illum_a, 0,
		WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_GAMMA22, 0, 0, 0, 0);
	int pass2 = test_desc_ready_generic(app, desc);
	print_result("custom primaries Illuminant A", pass2);
	wp_image_description_v1_destroy(desc);

	return pass && pass2;
}

static int
test_luminances(struct app *app)
{
	if (!(app->supported_features &
		    (1u << WP_COLOR_MANAGER_V1_FEATURE_SET_LUMINANCES))) {
		print_result("valid luminances", -1);
		return 1;
	}
	struct wp_image_description_v1 *desc = create_parametric_desc(
		app, NULL, WP_COLOR_MANAGER_V1_PRIMARIES_SRGB,
		WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_GAMMA22, 1,
		2000, 80, 80);
	int pass = test_desc_ready_generic(app, desc);
	print_result("valid luminances", pass);
	wp_image_description_v1_destroy(desc);
	return pass;
}

static int
test_mastering(struct app *app)
{
	if (!(app->supported_features &
		    (1u << WP_COLOR_MANAGER_V1_FEATURE_SET_MASTERING_DISPLAY_PRIMARIES))) {
		print_result("mastering display primaries", -1);
		return 1;
	}
	struct wp_image_description_creator_params_v1 *creator;
	creator = wp_color_manager_v1_create_parametric_creator(app->color_manager);
	wp_image_description_creator_params_v1_set_primaries_named(creator,
		WP_COLOR_MANAGER_V1_PRIMARIES_BT2020);
	wp_image_description_creator_params_v1_set_tf_named(creator,
		WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_ST2084_PQ);
	int32_t mastering[8] = {
		340000, 160000,
		132500, 345000,
		75000, 3000,
		312700, 329000,
	};
	wp_image_description_creator_params_v1_set_mastering_display_primaries(
		creator, mastering[0], mastering[1], mastering[2], mastering[3],
		mastering[4], mastering[5], mastering[6], mastering[7]);
	wp_image_description_creator_params_v1_set_mastering_luminance(
		creator, 5, 1000);
	struct wp_image_description_v1 *desc;
	desc = wp_image_description_creator_params_v1_create(creator);
	int pass = test_desc_ready_generic(app, desc);
	print_result("mastering display primaries", pass);
	wp_image_description_v1_destroy(desc);
	return pass;
}

static int
test_cll_fall(struct app *app)
{
	struct wp_image_description_creator_params_v1 *creator;
	creator = wp_color_manager_v1_create_parametric_creator(app->color_manager);
	wp_image_description_creator_params_v1_set_primaries_named(creator,
		WP_COLOR_MANAGER_V1_PRIMARIES_BT2020);
	wp_image_description_creator_params_v1_set_tf_named(creator,
		WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_ST2084_PQ);
	wp_image_description_creator_params_v1_set_max_cll(creator, 1000);
	wp_image_description_creator_params_v1_set_max_fall(creator, 500);
	struct wp_image_description_v1 *desc;
	desc = wp_image_description_creator_params_v1_create(creator);
	int pass = test_desc_ready_generic(app, desc);
	print_result("valid max_cll/max_fall", pass);
	wp_image_description_v1_destroy(desc);
	return pass;
}

static int
test_surface_feedback(struct app *app)
{
	if (!app->compositor) {
		print_result("surface feedback", 0);
		return 0;
	}
	struct wl_surface *surface = wl_compositor_create_surface(app->compositor);
	struct wp_color_management_surface_feedback_v1 *feedback;
	feedback = wp_color_manager_v1_get_surface_feedback(app->color_manager,
		surface);
	struct wp_image_description_v1 *desc;
	desc = wp_color_management_surface_feedback_v1_get_preferred(feedback);
	struct test_desc d = {0};
	wp_image_description_v1_add_listener(desc, &test_desc_listener, &d);
	int pass = wait_test_desc(app, &d) && !d.failed;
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
	if (!(app->supported_features &
		    (1u << WP_COLOR_MANAGER_V1_FEATURE_ICC_V2_V4))) {
		print_result("icc description", -1);
		return 1;
	}
	const char *path = getenv("WRENK_TEST_ICC");
	if (!path) {
		print_result("icc description", -1);
		return 1;
	}
	int fd = open(path, O_RDONLY | O_CLOEXEC);
	if (fd < 0) {
		print_result("icc description", 0);
		return 0;
	}
	struct stat st;
	if (fstat(fd, &st) < 0) {
		close(fd);
		print_result("icc description", 0);
		return 0;
	}
	struct wp_image_description_creator_icc_v1 *creator;
	creator = wp_color_manager_v1_create_icc_creator(app->color_manager);
	wp_image_description_creator_icc_v1_set_icc_file(creator, fd, 0,
		(uint32_t)st.st_size);
	struct wp_image_description_v1 *desc;
	desc = wp_image_description_creator_icc_v1_create(creator);
	close(fd);
	int pass = test_desc_ready_generic(app, desc);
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

static int
test_invalid_luminance(void)
{
	struct app *app = connect_test_app();
	if (!app)
		return 0;
	if (!(app->supported_features &
		    (1u << WP_COLOR_MANAGER_V1_FEATURE_SET_LUMINANCES))) {
		print_result("invalid luminance ref<=min", -1);
		app_destroy(app);
		return 1;
	}
	struct wp_image_description_v1 *desc = create_parametric_desc(
		app, NULL, WP_COLOR_MANAGER_V1_PRIMARIES_SRGB,
		WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_GAMMA22, 1,
		2000, 80, 10);
	struct test_desc d = {0};
	wp_image_description_v1_add_listener(desc, &test_desc_listener, &d);
	(void)wait_test_desc(app, &d);
	uint32_t err = wl_display_get_protocol_error(app->display, NULL, NULL);
	int pass = err != 0;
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
	if (!app)
		return 0;
	struct wp_image_description_creator_params_v1 *creator;
	creator = wp_color_manager_v1_create_parametric_creator(app->color_manager);
	wp_image_description_creator_params_v1_set_primaries_named(creator,
		WP_COLOR_MANAGER_V1_PRIMARIES_BT2020);
	wp_image_description_creator_params_v1_set_tf_named(creator,
		WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_ST2084_PQ);
	wp_image_description_creator_params_v1_set_max_cll(creator, 500);
	wp_image_description_creator_params_v1_set_max_fall(creator, 1000);
	struct wp_image_description_v1 *desc;
	desc = wp_image_description_creator_params_v1_create(creator);
	struct test_desc d = {0};
	wp_image_description_v1_add_listener(desc, &test_desc_listener, &d);
	(void)wait_test_desc(app, &d);
	uint32_t err = wl_display_get_protocol_error(app->display, NULL, NULL);
	int pass = err != 0;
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

	(void)argc;
	(void)argv;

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
