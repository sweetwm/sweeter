#ifndef SWEETGREET_WAYLAND_WINDOW_H
#define SWEETGREET_WAYLAND_WINDOW_H

#include <stdbool.h>
#include <stdint.h>

#include "config/config.h"
#include "wayland/display.h"

// the fullscreen toplevel and the background it shows
struct window {
	struct wl_surface *surface;
	struct wp_viewport *viewport;
	struct xdg_surface *xdg_surface;
	struct xdg_toplevel *toplevel;
	struct wl_buffer *solid;
	// logical sizes, 0 where the compositor gave none
	int32_t width;
	int32_t height;
	int32_t bounds_width;
	int32_t bounds_height;
	int32_t shown_width;
	int32_t shown_height;
	uint32_t serial;
	bool configure_pending;
	bool attached;
};

// asks for fullscreen and commits with no buffer
bool window_create(struct window *window, const struct display *display,
	struct color color);

// acks the latest configure and commits its size; true when it committed
bool window_render(struct window *window);

void window_destroy(struct window *window);

#endif
