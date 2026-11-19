#ifndef SWEETGREET_WAYLAND_DISPLAY_H
#define SWEETGREET_WAYLAND_DISPLAY_H

#include <stdbool.h>

struct display {
	struct wl_display *wl;
	struct wl_registry *registry;
	struct wl_compositor *compositor;
	struct wl_shm *shm;
	struct xdg_wm_base *wm_base;
	struct wp_viewporter *viewporter;
};

// connects and binds the required globals in one roundtrip
bool display_connect(struct display *display);

// logs why the connection ended, including any protocol error
void display_log_lost(struct display *display);

void display_disconnect(struct display *display);

#endif
