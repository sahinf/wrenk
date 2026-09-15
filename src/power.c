#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <getopt.h>
#include "power.h"
#include "registry.h"
#include "output.h"

int
cmd_power(int argc, char **argv)
{
	(void)argc;
	(void)argv;
	fprintf(stderr, "Error: power: not implemented yet\n");
	return 1;
}

int
cmd_brightness(int argc, char **argv)
{
	(void)argc;
	(void)argv;
	fprintf(stderr, "Error: brightness: not implemented yet\n");
	return 1;
}

int
cmd_power_info(int argc, char **argv)
{
	struct app *app;
	struct output *output;

	(void)argc;
	(void)argv;

	app = app_new();
	if (!app) {
		fprintf(stderr, "Error: out of memory\n");
		return 1;
	}
	if (app_connect(app) != 0) {
		app_destroy(app);
		return 1;
	}
	app_roundtrip(app);

	wl_list_for_each(output, &app->outputs, link) {
		printf("%s\n", output->name ? output->name : "<unknown>");
	}

	app_destroy(app);
	return 0;
}
