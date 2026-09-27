#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>
#include <getopt.h>
#include <fnmatch.h>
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

static void
power_registry_global(void *data, struct wl_registry *registry, uint32_t name,
	const char *interface, uint32_t version)
{
	struct app *app = data;

	if (strcmp(interface, zwlr_output_power_manager_v1_interface.name) == 0) {
		uint32_t bind_version = version < 2 ? version : 2;
		app->power_manager = wl_registry_bind(registry, name,
			&zwlr_output_power_manager_v1_interface, bind_version);
		app->power_manager_version = bind_version;
	}
}

static void
power_registry_global_remove(void *data, struct wl_registry *registry,
	uint32_t name)
{
}

static const struct wl_registry_listener power_registry_listener = {
	.global = power_registry_global,
	.global_remove = power_registry_global_remove,
};

static int
bind_power_manager(struct app *app)
{
	struct wl_registry *registry;

	if (app->power_manager)
		return 0;
	registry = wl_display_get_registry(app->display);
	if (!registry)
		return -1;
	wl_registry_add_listener(registry, &power_registry_listener, app);
	wl_display_roundtrip(app->display);
	wl_registry_destroy(registry);
	return app->power_manager ? 0 : -1;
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

static int
pattern_matches(const char *pattern, struct output *output)
{
	if (strcmp(pattern, "*") == 0)
		return 1;
	return output->name && fnmatch(pattern, output->name, 0) == 0;
}

static int
output_matches(struct output *output, int all, const char *name,
	const char *except)
{
	int match;

	if (all)
		match = 1;
	else if (!name)
		match = 0;
	else
		match = pattern_matches(name, output);
	if (!match)
		return 0;
	if (except && pattern_matches(except, output))
		return 0;
	return 1;
}

static int
strip_except_arg(int *argc, char **argv, const char **except)
{
	int i, j;

	*except = NULL;
	for (i = 0, j = 0; i < *argc; i++) {
		if (strcmp(argv[i], "--except") == 0) {
			if (++i >= *argc) {
				fprintf(stderr,
					"Error: --except needs a pattern\n");
				return -1;
			}
			*except = argv[i];
		} else if (strncmp(argv[i], "--except=", 9) == 0) {
			*except = argv[i] + 9;
		} else {
			argv[j++] = argv[i];
		}
	}
	*argc = j;
	return 0;
}

int
cmd_power(int argc, char **argv)
{
	struct app *app;
	struct output *output;
	const char *mode_arg, *output_arg = NULL;
	const char *except = NULL;
	uint32_t mode;
	int all = 0;

	if (strip_except_arg(&argc, argv, &except) != 0)
		return 1;
	if (argc < 2) {
		fprintf(stderr, "Error: usage: power on|off|toggle [PATTERN] [--except PATTERN]\n");
		return 1;
	}
	mode_arg = argv[1];
	if (argc >= 3)
		output_arg = argv[2];
	if (!output_arg || strcmp(output_arg, "*") == 0)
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

	app = app_connect_new();
	if (!app)
		return 1;
	app_roundtrip(app);
	app_roundtrip(app);

	if (bind_power_manager(app) != 0) {
		fprintf(stderr, "Error: output power manager not available\n");
		app_destroy(app);
		return 1;
	}

	int found = 0;
	wl_list_for_each(output, &app->outputs, link) {
		if (!output_matches(output, all, output_arg, except))
			continue;
		found = 1;
		output_ensure_power(output);
	}
	if (!found) {
		if (output_arg)
			fprintf(stderr, "Error: output '%s' not found\n", output_arg);
		else
			fprintf(stderr, "Error: no outputs\n");
		app_destroy(app);
		return 1;
	}

	app_roundtrip(app);

	wl_list_for_each(output, &app->outputs, link) {
		uint32_t set_mode;

		if (!output_matches(output, all, output_arg, except))
			continue;
		if (!output->power)
			continue;

		set_mode = mode;
		if (mode == (uint32_t)-1) {
			if (output->power_mode == ZWLR_OUTPUT_POWER_V1_MODE_ON)
				set_mode = ZWLR_OUTPUT_POWER_V1_MODE_OFF;
			else
				set_mode = ZWLR_OUTPUT_POWER_V1_MODE_ON;
		}
		zwlr_output_power_v1_set_mode(output->power, set_mode);
	}

	app_roundtrip(app);

	int failed = 0;
	wl_list_for_each(output, &app->outputs, link) {
		if (!output_matches(output, all, output_arg, except))
			continue;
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
	const char *except = NULL;
	int relative = 0;
	int all = 0;
	double percent;
	char *end;

	if (strip_except_arg(&argc, argv, &except) != 0)
		return 1;
	if (argc < 3) {
		fprintf(stderr, "Error: usage: brightness PATTERN VALUE [--except PATTERN]\n");
		return 1;
	}
	output_arg = argv[1];
	value_arg = argv[2];

	if (strcmp(output_arg, "*") == 0)
		all = 1;

	if (value_arg[0] == '+' || value_arg[0] == '-')
		relative = 1;

	errno = 0;
	percent = strtod(value_arg, &end);
	if (end == value_arg || *end != '\0' || errno == ERANGE) {
		fprintf(stderr, "Error: invalid brightness value '%s'\n",
			value_arg);
		return 1;
	}

	app = app_connect_new();
	if (!app)
		return 1;
	app_roundtrip(app);
	app_roundtrip(app);

	if (bind_power_manager(app) != 0) {
		fprintf(stderr, "Error: output power manager not available\n");
		app_destroy(app);
		return 1;
	}
	if (app->power_manager_version < 2) {
		fprintf(stderr, "Error: brightness requires output power manager v2\n");
		app_destroy(app);
		return 1;
	}

	int found = 0;
	wl_list_for_each(output, &app->outputs, link) {
		if (!output_matches(output, all, output_arg, except))
			continue;
		found = 1;
		output_ensure_power(output);
	}
	if (!found) {
		fprintf(stderr, "Error: output '%s' not found\n", output_arg);
		app_destroy(app);
		return 1;
	}

	app_roundtrip(app);

	int applied = 0;
	wl_list_for_each(output, &app->outputs, link) {
		double p = percent;

		if (!output_matches(output, all, output_arg, except))
			continue;
		if (!output->power)
			continue;

		if (relative) {
			if (!output->has_brightness) {
				fprintf(stderr,
					"Error: output '%s' does not report brightness, skipping\n",
					output->name ? output->name : "<unknown>");
				continue;
			}
			p += brightness_to_percent(output->brightness);
		}

		if (p < 0.0)
			p = 0.0;
		if (p > 100.0)
			p = 100.0;

		zwlr_output_power_v1_set_brightness(output->power,
			percent_to_brightness(p));
		applied++;
	}

	if (applied == 0) {
		fprintf(stderr, "Error: no matching output supports brightness\n");
		app_destroy(app);
		return 1;
	}

	app_roundtrip(app);

	int failed = 0;
	wl_list_for_each(output, &app->outputs, link) {
		if (!output_matches(output, all, output_arg, except))
			continue;
		if (output->failed) {
			fprintf(stderr,
				"Error: output '%s' brightness control failed\n",
				output->name ? output->name : "<unknown>");
			failed = 1;
		}
	}

	app_destroy(app);
	return failed ? 1 : 0;
}

int
cmd_power_info(int argc, char **argv)
{
	struct app *app;
	struct output *output;
	const char *output_arg = NULL;
	const char *except = NULL;
	int all = 0;

	if (strip_except_arg(&argc, argv, &except) != 0)
		return 1;
	if (argc >= 2)
		output_arg = argv[1];
	if (!output_arg || strcmp(output_arg, "*") == 0)
		all = 1;

	app = app_connect_new();
	if (!app)
		return 1;
	app_roundtrip(app);
	app_roundtrip(app);

	bind_power_manager(app);
	if (app->power_manager) {
		wl_list_for_each(output, &app->outputs, link) {
			if (!output_matches(output, all, output_arg, except))
				continue;
			output_ensure_power(output);
		}
		app_roundtrip(app);
	}

	int found = 0;
	wl_list_for_each(output, &app->outputs, link) {
		if (!output_matches(output, all, output_arg, except))
			continue;
		found = 1;

		printf("%s:", output->name ? output->name : "<unknown>");
		if (output->power)
			printf(" mode=%s", mode_name(output->power_mode));
		if (output->has_brightness)
			printf(", brightness=%.2f%%",
				brightness_to_percent(output->brightness));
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
