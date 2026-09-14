#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wayland-client.h>
#include "registry.h"

#include "wlr-output-power-management-unstable-v1-client-protocol.h"
#include "color-management-v1-client-protocol.h"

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
	if (!app)
		return;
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
	return 0;
}

void
app_roundtrip(struct app *app)
{
	wl_display_roundtrip(app->display);
}
