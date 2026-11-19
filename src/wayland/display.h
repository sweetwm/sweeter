#ifndef SWEETGREET_WAYLAND_DISPLAY_H
#define SWEETGREET_WAYLAND_DISPLAY_H

#include <stdbool.h>
#include <wayland-util.h>

struct input;

struct display {
	struct wl_display *wl;
	struct wl_registry *registry;
	struct wl_compositor *compositor;
	struct wl_subcompositor *subcompositor;
	struct wl_shm *shm;
	struct xdg_wm_base *wm_base;
	struct wp_viewporter *viewporter;
	// optional; integer scales without it
	struct wp_fractional_scale_manager_v1 *fractional_scale;
	struct wl_list seats;
	// every seat's keyboard types into it
	struct input *input;
};

// connects and binds the required globals in one roundtrip
bool display_connect(struct display *display, struct input *input);

// logs why the connection ended, including any protocol error
void display_log_lost(struct display *display);

void display_disconnect(struct display *display);

#endif
