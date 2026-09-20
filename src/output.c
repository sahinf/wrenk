#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wayland-client.h>
#include "output.h"
#include "wlr-output-power-management-unstable-v1-client-protocol.h"

/* wl_output events we have to bind but do not use. */
static void
output_handle_geometry(void *data, struct wl_output *wl_output, int32_t x,
	int32_t y, int32_t physical_width, int32_t physical_height,
	int32_t subpixel, const char *make, const char *model,
	int32_t transform)
{
	(void)data;
	(void)wl_output;
	(void)x;
	(void)y;
	(void)physical_width;
	(void)physical_height;
	(void)subpixel;
	(void)make;
	(void)model;
	(void)transform;
}

static void
output_handle_mode(void *data, struct wl_output *wl_output, uint32_t flags,
	int32_t width, int32_t height, int32_t refresh)
{
	(void)data;
	(void)wl_output;
	(void)flags;
	(void)width;
	(void)height;
	(void)refresh;
}

static void
output_handle_done(void *data, struct wl_output *wl_output)
{
	(void)data;
	(void)wl_output;
}

static void
output_handle_scale(void *data, struct wl_output *wl_output, int32_t factor)
{
	(void)data;
	(void)wl_output;
	(void)factor;
}

static void
output_handle_name(void *data, struct wl_output *wl_output, const char *name)
{
	struct output *output = data;
	(void)wl_output;
	free(output->name);
	output->name = strdup(name);
}

static void
output_handle_description(void *data, struct wl_output *wl_output,
	const char *description)
{
	(void)data;
	(void)wl_output;
	(void)description;
}

static const struct wl_output_listener output_listener = {
	.geometry = output_handle_geometry,
	.mode = output_handle_mode,
	.done = output_handle_done,
	.scale = output_handle_scale,
	.name = output_handle_name,
	.description = output_handle_description,
};

static void
power_handle_mode(void *data, struct zwlr_output_power_v1 *power,
	uint32_t mode)
{
	struct output *output = data;
	output->power_mode = mode;
}

static void
power_handle_failed(void *data, struct zwlr_output_power_v1 *power)
{
	struct output *output = data;
	output->failed = 1;
	if (output->power == power) {
		zwlr_output_power_v1_destroy(output->power);
		output->power = NULL;
	}
}

static void
power_handle_brightness(void *data, struct zwlr_output_power_v1 *power,
	uint32_t value)
{
	struct output *output = data;
	output->brightness = value;
	output->has_brightness = 1;
}

static const struct zwlr_output_power_v1_listener power_listener = {
	.mode = power_handle_mode,
	.failed = power_handle_failed,
	.brightness = power_handle_brightness,
};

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

	uint32_t bind_version = version < 4 ? version : 4;
	output->wl_output = wl_registry_bind(app->registry, global_name,
		&wl_output_interface, bind_version);
	wl_output_add_listener(output->wl_output, &output_listener, output);

	return output;
}

int
output_ensure_power(struct output *output)
{
	if (output->power)
		return 0;
	if (!output->app->power_manager)
		return -1;
	output->power = zwlr_output_power_manager_v1_get_output_power(
		output->app->power_manager, output->wl_output);
	zwlr_output_power_v1_add_listener(output->power, &power_listener, output);
	return 0;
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
