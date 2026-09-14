#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wayland-client.h>
#include "output.h"
#include "wlr-output-power-management-unstable-v1-client-protocol.h"

struct output *
output_create(struct app *app, uint32_t global_name, uint32_t version)
{
	struct output *output = calloc(1, sizeof(*output));
	if (!output)
		return NULL;
	output->app = app;
	output->global_name = global_name;
	output->power_mode = (uint32_t)-1;
	wl_list_insert(app->outputs.prev, &output->link);
	(void)version;
	return output;
}

void
output_destroy(struct output *output)
{
	if (!output)
		return;
	if (output->power)
		zwlr_output_power_v1_destroy(output->power);
	if (output->wl_output)
		wl_output_destroy(output->wl_output);
	free(output->name);
	wl_list_remove(&output->link);
	free(output);
}

struct output *
output_find_by_name(struct app *app, const char *name)
{
	struct output *output;
	wl_list_for_each(output, &app->outputs, link) {
		if (output->name && name && strcmp(output->name, name) == 0)
			return output;
	}
	return NULL;
}
