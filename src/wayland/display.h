#ifndef SWEETER_WAYLAND_DISPLAY_H
#define SWEETER_WAYLAND_DISPLAY_H

#include <stdbool.h>
#include <wayland-util.h>

#include "wayland/idle.h"
#include "wayland/outputs.h"

struct input;
struct window;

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
	// optional; the compositor's cursor stays without it
	struct wp_cursor_shape_manager_v1 *cursor_shape;
	struct wl_list seats;
	// on the first seat
	struct idle idle;
	// where the window lies, for a window that spans several
	struct outputs outputs;
	// every seat's keyboard types into it, and its pointer presses there
	struct input *input;
	// what a pointer is over, set once the window exists
	const struct window *window;
};

// connects and binds the required globals in one roundtrip
bool display_connect(struct display *display, struct input *input);

// logs why the connection ended, including any protocol error
void display_log_lost(struct display *display);

// no input on the first seat for ms sets idle.idled; the count starts
// over on every call, and 0 watches nothing
void display_idle(struct display *display, uint32_t ms);

void display_disconnect(struct display *display);

#endif
