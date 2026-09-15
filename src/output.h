#ifndef WRENK_OUTPUT_H
#define WRENK_OUTPUT_H

#include <wayland-client.h>
#include "registry.h"

struct zwlr_output_power_v1;

struct output {
	struct wl_list link;
	struct app *app;
	struct wl_output *wl_output;
	uint32_t global_name;
	char *name;
	struct zwlr_output_power_v1 *power;
	uint32_t power_mode;
	int has_brightness;
	uint32_t brightness;
	int failed;
};

struct output *output_create(struct app *app, uint32_t global_name,
	uint32_t version);
void output_destroy(struct output *output);
struct output *output_find_by_name(struct app *app, const char *name);
int output_ensure_power(struct output *output);

#endif
