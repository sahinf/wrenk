#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <getopt.h>
#include <math.h>
#include <stdint.h>
#include "power.h"
#include "registry.h"
#include "output.h"

#include "wlr-output-power-management-unstable-v1-client-protocol.h"

static const char *
mode_name(uint32_t mode)
{
	switch (mode) {
	case ZWLR_OUTPUT_POWER_V1_MODE_OFF:
		return "off";
	case ZWLR_OUTPUT_POWER_V1_MODE_ON:
		return "on";
	}
	return "unknown";
}

static int
ensure_all_power(struct app *app)
{
	struct output *output;
	int missing = 0;

	wl_list_for_each(output, &app->outputs, link) {
		if (output_ensure_power(output) != 0)
			missing = 1;
	}
	if (missing) {
		fprintf(stderr, "Error: output power manager not available\n");
		return -1;
	}
	return 0;
}

static uint32_t
percent_to_brightness(double percent)
{
	if (percent <= 0.0)
		return 0;
	if (percent >= 100.0)
		return UINT32_MAX;
	return (uint32_t)(percent / 100.0 * (double)UINT32_MAX + 0.5);
}

static double
brightness_to_percent(uint32_t value)
{
	return (double)value / (double)UINT32_MAX * 100.0;
}

int
cmd_power(int argc, char **argv)
{
	struct app *app;
	struct output *output;
	const char *mode_arg, *output_arg = NULL;
	uint32_t mode;
	int all = 0;

	if (argc < 2) {
		fprintf(stderr, "Error: usage: power on|off|toggle [OUTPUT|*]\n");
		return 1;
	}
	mode_arg = argv[1];
	if (argc >= 3)
		output_arg = argv[2];
	if (output_arg && strcmp(output_arg, "*") == 0)
		all = 1;

	if (strcmp(mode_arg, "on") == 0) {
		mode = ZWLR_OUTPUT_POWER_V1_MODE_ON;
	} else if (strcmp(mode_arg, "off") == 0) {
		mode = ZWLR_OUTPUT_POWER_V1_MODE_OFF;
	} else if (strcmp(mode_arg, "toggle") == 0) {
		mode = (uint32_t)-1;
	} else {
		fprintf(stderr, "Error: unknown power mode '%s'\n", mode_arg);
		return 1;
	}

	app = app_new();
	if (!app || app_connect(app) != 0) {
		fprintf(stderr, "Error: failed to connect\n");
		app_destroy(app);
		return 1;
	}
	app_roundtrip(app);

	if (ensure_all_power(app) != 0) {
		app_destroy(app);
		return 1;
	}
	app_roundtrip(app);

	int found = 0;
	wl_list_for_each(output, &app->outputs, link) {
		if (!all && output_arg) {
			if (!output->name || strcmp(output->name, output_arg) != 0)
				continue;
		}
		found = 1;

		uint32_t set_mode = mode;
		if (mode == (uint32_t)-1) {
			if (output->power_mode == ZWLR_OUTPUT_POWER_V1_MODE_ON)
				set_mode = ZWLR_OUTPUT_POWER_V1_MODE_OFF;
			else
				set_mode = ZWLR_OUTPUT_POWER_V1_MODE_ON;
		}
		zwlr_output_power_v1_set_mode(output->power, set_mode);
	}
	if (!found && output_arg) {
		fprintf(stderr, "Error: output '%s' not found\n", output_arg);
		app_destroy(app);
		return 1;
	}

	app_roundtrip(app);

	int failed = 0;
	wl_list_for_each(output, &app->outputs, link) {
		if (output->failed) {
			fprintf(stderr, "Error: output '%s' power control failed\n",
				output->name ? output->name : "<unknown>");
			failed = 1;
		}
	}

	app_destroy(app);
	return failed ? 1 : 0;
}

int
cmd_brightness(int argc, char **argv)
{
	struct app *app;
	struct output *output;
	const char *output_arg, *value_arg;
	int relative = 0;
	double percent;

	if (argc < 3) {
		fprintf(stderr, "Error: usage: brightness OUTPUT VALUE\n");
		return 1;
	}
	output_arg = argv[1];
	value_arg = argv[2];

	if (value_arg[0] == '+' || value_arg[0] == '-') {
		relative = 1;
		percent = strtod(value_arg, NULL);
	} else {
		percent = strtod(value_arg, NULL);
	}

	app = app_new();
	if (!app || app_connect(app) != 0) {
		fprintf(stderr, "Error: failed to connect\n");
		app_destroy(app);
		return 1;
	}
	app_roundtrip(app);
	app_roundtrip(app);

	output = output_find_by_name(app, output_arg);
	if (!output) {
		fprintf(stderr, "Error: output '%s' not found\n", output_arg);
		app_destroy(app);
		return 1;
	}
	if (output_ensure_power(output) != 0) {
		fprintf(stderr, "Error: output power manager not available\n");
		app_destroy(app);
		return 1;
	}
	app_roundtrip(app);

	if (relative) {
		if (!output->has_brightness) {
			fprintf(stderr, "Error: output '%s' does not report brightness\n",
				output->name ? output->name : "<unknown>");
			app_destroy(app);
			return 1;
		}
		percent += brightness_to_percent(output->brightness);
	}

	if (percent < 0.0)
		percent = 0.0;
	if (percent > 100.0)
		percent = 100.0;

	zwlr_output_power_v1_set_brightness(output->power,
		percent_to_brightness(percent));
	app_roundtrip(app);

	if (output->failed) {
		fprintf(stderr, "Error: output '%s' brightness control failed\n",
			output->name ? output->name : "<unknown>");
		app_destroy(app);
		return 1;
	}

	app_destroy(app);
	return 0;
}

int
cmd_power_info(int argc, char **argv)
{
	struct app *app;
	struct output *output;
	const char *output_arg = NULL;
	int all = 0;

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

	if (ensure_all_power(app) != 0) {
		app_destroy(app);
		return 1;
	}
	app_roundtrip(app);

	int found = 0;
	wl_list_for_each(output, &app->outputs, link) {
		if (!all && output_arg) {
			if (!output->name || strcmp(output->name, output_arg) != 0)
				continue;
		}
		found = 1;

		printf("%s: mode=%s", output->name ? output->name : "<unknown>",
			mode_name(output->power_mode));
		if (output->has_brightness)
			printf(", brightness=%.2f%%", brightness_to_percent(output->brightness));
		if (output->failed)
			printf(", failed");
		printf("\n");
	}
	if (!found && output_arg) {
		fprintf(stderr, "Error: output '%s' not found\n", output_arg);
		app_destroy(app);
		return 1;
	}

	app_destroy(app);
	return 0;
}
