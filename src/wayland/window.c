#include "wayland/window.h"

#include <wayland-client.h>

#include "log.h"
#include "viewporter-client-protocol.h"
#include "wayland/buffer.h"
#include "xdg-shell-client-protocol.h"

static void surface_configure(
	void *data, struct xdg_surface *xdg_surface, uint32_t serial) {
	(void)xdg_surface;
	struct window *window = data;
	window->serial = serial;
	window->configure_pending = true;
}

static const struct xdg_surface_listener surface_listener = {
	.configure = surface_configure,
};

static void toplevel_configure(void *data, struct xdg_toplevel *toplevel,
	int32_t width, int32_t height, struct wl_array *states) {
	(void)toplevel;
	(void)states;
	struct window *window = data;
	window->width = width > 0 ? width : 0;
	window->height = height > 0 ? height : 0;
}

// the greeter has nowhere to go
static void toplevel_close(void *data, struct xdg_toplevel *toplevel) {
	(void)data;
	(void)toplevel;
}

static void toplevel_configure_bounds(void *data, struct xdg_toplevel *toplevel,
	int32_t width, int32_t height) {
	(void)toplevel;
	struct window *window = data;
	window->bounds_width = width > 0 ? width : 0;
	window->bounds_height = height > 0 ? height : 0;
}

static const struct xdg_toplevel_listener toplevel_listener = {
	.configure = toplevel_configure,
	.close = toplevel_close,
	.configure_bounds = toplevel_configure_bounds,
};

// the opaque region is clipped to the surface, so one covers every size
static bool set_opaque(
	struct window *window, struct wl_compositor *compositor) {
	struct wl_region *region = wl_compositor_create_region(compositor);
	if (!region) {
		return false;
	}
	wl_region_add(region, 0, 0, INT32_MAX, INT32_MAX);
	wl_surface_set_opaque_region(window->surface, region);
	wl_region_destroy(region);
	return true;
}

bool window_create(struct window *window, const struct display *display,
	struct color color) {
	*window = (struct window){0};
	window->solid = buffer_solid(display->shm, color);
	if (!window->solid) {
		return false;
	}
	window->surface = wl_compositor_create_surface(display->compositor);
	if (!window->surface) {
		log_error("failed to create the window surface");
		return false;
	}
	window->viewport = wp_viewporter_get_viewport(
		display->viewporter, window->surface);
	window->xdg_surface =
		xdg_wm_base_get_xdg_surface(display->wm_base, window->surface);
	window->toplevel = window->xdg_surface ? xdg_surface_get_toplevel(
							 window->xdg_surface)
					       : NULL;
	if (!window->viewport || !window->toplevel ||
		!set_opaque(window, display->compositor)) {
		log_error("failed to create the window");
		return false;
	}
	xdg_surface_add_listener(
		window->xdg_surface, &surface_listener, window);
	xdg_toplevel_add_listener(window->toplevel, &toplevel_listener, window);
	xdg_toplevel_set_app_id(window->toplevel, "sweetgreet");
	xdg_toplevel_set_title(window->toplevel, "Sweetgreet");
	xdg_toplevel_set_fullscreen(window->toplevel, NULL);
	wl_surface_commit(window->surface);
	return true;
}

// a 0 side is ours to pick: the bounds, else the size already shown
static int32_t pick(int32_t configured, int32_t bounds, int32_t shown) {
	return configured > 0 ? configured : bounds > 0 ? bounds : shown;
}

bool window_render(struct window *window) {
	if (!window->configure_pending) {
		return false;
	}
	window->configure_pending = false;
	xdg_surface_ack_configure(window->xdg_surface, window->serial);
	int32_t width =
		pick(window->width, window->bounds_width, window->shown_width);
	int32_t height = pick(
		window->height, window->bounds_height, window->shown_height);
	if (width <= 0 || height <= 0) {
		log_warn("the compositor left the window size to us and gave "
			 "no bounds; showing it at 1x1");
	} else if (width != window->shown_width ||
		   height != window->shown_height) {
		wp_viewport_set_destination(window->viewport, width, height);
		window->shown_width = width;
		window->shown_height = height;
		log_debug("window size %dx%d", width, height);
	}
	// the pixel never changes, so it stays attached from the first frame
	if (!window->attached) {
		wl_surface_attach(window->surface, window->solid, 0, 0);
		wl_surface_damage_buffer(window->surface, 0, 0, 1, 1);
		window->attached = true;
	}
	wl_surface_commit(window->surface);
	return true;
}

// the roles go before their surface, the buffer after it
void window_destroy(struct window *window) {
	if (window->toplevel) {
		xdg_toplevel_destroy(window->toplevel);
	}
	if (window->xdg_surface) {
		xdg_surface_destroy(window->xdg_surface);
	}
	if (window->viewport) {
		wp_viewport_destroy(window->viewport);
	}
	if (window->surface) {
		wl_surface_destroy(window->surface);
	}
	if (window->solid) {
		wl_buffer_destroy(window->solid);
	}
	*window = (struct window){0};
}
