#ifndef WRENK_REGISTRY_H
#define WRENK_REGISTRY_H

#include <wayland-client.h>
#include <wayland-util.h>

struct zwlr_output_power_manager_v1;
struct wp_color_manager_v1;

struct app {
	struct wl_display *display;
	struct wl_registry *registry;
	struct wl_compositor *compositor;
	struct zwlr_output_power_manager_v1 *power_manager;
	uint32_t power_manager_version;
	struct wp_color_manager_v1 *color_manager;
	uint32_t color_manager_version;
	struct wl_list outputs;

	uint32_t supported_intents;
	uint32_t supported_features;
	uint32_t supported_tf;
	uint32_t supported_primaries;
	int color_done;
};

struct app *app_new(void);
void app_destroy(struct app *app);
int app_connect(struct app *app);
struct app *app_connect_new(void);
void app_roundtrip(struct app *app);

#endif
