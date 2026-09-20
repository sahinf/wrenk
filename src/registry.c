#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wayland-client.h>
#include "registry.h"
#include "output.h"

#include "wlr-output-power-management-unstable-v1-client-protocol.h"
#include "color-management-v1-client-protocol.h"

static void
color_manager_supported_intent(void *data,
	struct wp_color_manager_v1 *manager, uint32_t render_intent)
{
	struct app *app = data;
	app->supported_intents |= 1u << render_intent;
}

static void
color_manager_supported_feature(void *data,
	struct wp_color_manager_v1 *manager, uint32_t feature)
{
	struct app *app = data;
	app->supported_features |= 1u << feature;
}

static void
color_manager_supported_tf_named(void *data,
	struct wp_color_manager_v1 *manager, uint32_t tf)
{
	struct app *app = data;
	app->supported_tf |= 1u << tf;
}

static void
color_manager_supported_primaries_named(void *data,
	struct wp_color_manager_v1 *manager, uint32_t primaries)
{
	struct app *app = data;
	app->supported_primaries |= 1u << primaries;
}

static void
color_manager_done(void *data, struct wp_color_manager_v1 *manager)
{
	struct app *app = data;
	app->color_done = 1;
}

static const struct wp_color_manager_v1_listener color_manager_listener = {
	.supported_intent = color_manager_supported_intent,
	.supported_feature = color_manager_supported_feature,
	.supported_tf_named = color_manager_supported_tf_named,
	.supported_primaries_named = color_manager_supported_primaries_named,
	.done = color_manager_done,
};

static void
registry_global(void *data, struct wl_registry *registry, uint32_t name,
	const char *interface, uint32_t version)
{
	struct app *app = data;

	if (strcmp(interface, wl_output_interface.name) == 0) {
		output_create(app, name, version);
	} else if (strcmp(interface, wl_compositor_interface.name) == 0) {
		app->compositor = wl_registry_bind(registry, name,
			&wl_compositor_interface,
			version < 5 ? version : 5);
	} else if (strcmp(interface,
			zwlr_output_power_manager_v1_interface.name) == 0) {
		app->power_manager = wl_registry_bind(registry, name,
			&zwlr_output_power_manager_v1_interface, 2);
	} else if (strcmp(interface, wp_color_manager_v1_interface.name) == 0) {
		app->color_manager = wl_registry_bind(registry, name,
			&wp_color_manager_v1_interface, 3);
		wp_color_manager_v1_add_listener(app->color_manager,
			&color_manager_listener, app);
	}
}

static void
registry_global_remove(void *data, struct wl_registry *registry, uint32_t name)
{
	struct app *app = data;
	struct output *output, *tmp;

	wl_list_for_each_safe(output, tmp, &app->outputs, link) {
		if (output->global_name == name) {
			output_destroy(output);
		}
	}
}

static const struct wl_registry_listener registry_listener = {
	.global = registry_global,
	.global_remove = registry_global_remove,
};

struct app *
app_new(void)
{
	struct app *app = calloc(1, sizeof(*app));
	if (!app)
		return NULL;
	wl_list_init(&app->outputs);
	return app;
}

void
app_destroy(struct app *app)
{
	struct output *output, *tmp;

	if (!app)
		return;
	wl_list_for_each_safe(output, tmp, &app->outputs, link) {
		output_destroy(output);
	}
	if (app->color_manager)
		wp_color_manager_v1_destroy(app->color_manager);
	if (app->power_manager)
		zwlr_output_power_manager_v1_destroy(app->power_manager);
	if (app->compositor)
		wl_compositor_destroy(app->compositor);
	if (app->registry)
		wl_registry_destroy(app->registry);
	if (app->display)
		wl_display_disconnect(app->display);
	free(app);
}

int
app_connect(struct app *app)
{
	app->display = wl_display_connect(NULL);
	if (!app->display) {
		fprintf(stderr, "Error: failed to connect to Wayland display\n");
		return -1;
	}
	app->registry = wl_display_get_registry(app->display);
	if (!app->registry) {
		fprintf(stderr, "Error: failed to get registry\n");
		return -1;
	}
	wl_registry_add_listener(app->registry, &registry_listener, app);
	return 0;
}

struct app *
app_connect_new(void)
{
	struct app *app = app_new();
	if (!app || app_connect(app) != 0) {
		fprintf(stderr, "Error: failed to connect\n");
		app_destroy(app);
		return NULL;
	}
	return app;
}

void
app_roundtrip(struct app *app)
{
	wl_display_roundtrip(app->display);
}
