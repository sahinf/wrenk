#ifndef WRENK_REGISTRY_H
#define WRENK_REGISTRY_H

#include <wayland-client.h>
#include <wayland-util.h>

struct zwlr_output_power_manager_v1;
struct wp_color_manager_v1;

struct app {
	struct wl_display *display;
	struct wl_registry *registry;
	struct zwlr_output_power_manager_v1 *power_manager;
	struct wp_color_manager_v1 *color_manager;
	struct wl_list outputs;
};

struct app *app_new(void);
void app_destroy(struct app *app);
int app_connect(struct app *app);
void app_roundtrip(struct app *app);

#endif
