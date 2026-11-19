#include "wayland/window.h"

#include <wayland-client.h>

#include "fractional-scale-v1-client-protocol.h"
#include "log.h"
#include "viewporter-client-protocol.h"
#include "wayland/buffer.h"
#include "wayland/panel.h"
#include "wayland/scale.h"
#include "xdg-shell-client-protocol.h"

static uint32_t effective_scale(const struct window *window) {
	if (window->fractional_scale) {
		return window->fractional_scale;
	}
	return (uint32_t)window->buffer_scale * SCALE_DENOMINATOR;
}

static void set_scale(
	struct window *window, uint32_t fractional, int32_t buffer) {
	uint32_t old = effective_scale(window);
	window->fractional_scale = fractional;
	window->buffer_scale = buffer;
	uint32_t scale = effective_scale(window);
	if (scale != old) {
		// before the UI exists the integer and fractional events race
		log_at(window->ui ? LOG_INFO : LOG_DEBUG, "scale is now %.3f",
			scale_factor(scale));
		window->relayout = true;
		window->ui_failed = false;
	}
}

static void preferred_scale(
	void *data, struct wp_fractional_scale_v1 *fractional, uint32_t scale) {
	(void)fractional;
	struct window *window = data;
	if (!scale_valid(scale)) {
		log_warn("ignoring scale %u/%d", scale, SCALE_DENOMINATOR);
		return;
	}
	window->scale_known = true;
	set_scale(window, scale, window->buffer_scale);
}

static const struct wp_fractional_scale_v1_listener fractional_listener = {
	.preferred_scale = preferred_scale,
};

static void surface_enter(
	void *data, struct wl_surface *surface, struct wl_output *output) {
	(void)data;
	(void)surface;
	(void)output;
}

static void surface_leave(
	void *data, struct wl_surface *surface, struct wl_output *output) {
	(void)data;
	(void)surface;
	(void)output;
}

static void surface_buffer_scale(
	void *data, struct wl_surface *surface, int32_t factor) {
	(void)surface;
	struct window *window = data;
	if (factor < 1 || factor > SCALE_MAX / SCALE_DENOMINATOR) {
		log_warn("ignoring scale %d", factor);
		return;
	}
	// with a fractional scale coming, this one is only its rounding
	window->scale_known |= !window->fractional;
	set_scale(window, window->fractional_scale, factor);
}

static void surface_buffer_transform(
	void *data, struct wl_surface *surface, uint32_t transform) {
	(void)data;
	(void)surface;
	(void)transform;
}

static const struct wl_surface_listener wl_surface_listener = {
	.enter = surface_enter,
	.leave = surface_leave,
	.preferred_buffer_scale = surface_buffer_scale,
	.preferred_buffer_transform = surface_buffer_transform,
};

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

static bool add_fractional(
	struct window *window, const struct display *display) {
	if (!display->fractional_scale) {
		return true;
	}
	window->fractional =
		wp_fractional_scale_manager_v1_get_fractional_scale(
			display->fractional_scale, window->surface);
	if (!window->fractional) {
		return false;
	}
	wp_fractional_scale_v1_add_listener(
		window->fractional, &fractional_listener, window);
	return true;
}

bool window_create(struct window *window, const struct display *display,
	struct color color) {
	*window = (struct window){.display = display, .buffer_scale = 1};
	window->solid = buffer_solid(display->shm, color);
	if (!window->solid) {
		return false;
	}
	window->surface = wl_compositor_create_surface(display->compositor);
	if (!window->surface) {
		log_error("failed to create the window surface");
		return false;
	}
	wl_surface_add_listener(window->surface, &wl_surface_listener, window);
	window->viewport = wp_viewporter_get_viewport(
		display->viewporter, window->surface);
	window->xdg_surface =
		xdg_wm_base_get_xdg_surface(display->wm_base, window->surface);
	window->toplevel = window->xdg_surface ? xdg_surface_get_toplevel(
							 window->xdg_surface)
					       : NULL;
	if (!window->viewport || !window->toplevel ||
		!add_fractional(window, display) ||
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
	// no scale event can come, so the UI need not wait for one
	window->scale_known =
		!window->fractional &&
		wl_surface_get_version(window->surface) <
			WL_SURFACE_PREFERRED_BUFFER_SCALE_SINCE_VERSION;
	return true;
}

static void first_frame_done(
	void *data, struct wl_callback *callback, uint32_t ms) {
	(void)ms;
	struct window *window = data;
	wl_callback_destroy(callback);
	window->first_frame = NULL;
	window->presented = true;
}

static const struct wl_callback_listener first_frame_listener = {
	.done = first_frame_done,
};

// the pixel never changes, so it stays attached from the first frame
static void attach(struct window *window) {
	wl_surface_attach(window->surface, window->solid, 0, 0);
	wl_surface_damage_buffer(window->surface, 0, 0, 1, 1);
	window->first_frame = wl_surface_frame(window->surface);
	if (window->first_frame) {
		wl_callback_add_listener(
			window->first_frame, &first_frame_listener, window);
	} else {
		window->presented = true;
	}
	window->attached = true;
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
		window->relayout = true;
		window->ui_failed = false;
		log_debug("window size %dx%d", width, height);
	}
	if (!window->attached) {
		attach(window);
	}
	wl_surface_commit(window->surface);
	return true;
}

static void drop_ui(struct window *window) {
	for (int i = 0; i < UI_PARTS; i++) {
		panel_destroy(window->panels[i]);
		window->panels[i] = NULL;
	}
	ui_destroy(window->ui);
	window->ui = NULL;
}

static bool create_ui(struct window *window, const struct ui_content *content) {
	window->ui = ui_create(content, effective_scale(window));
	if (!window->ui) {
		return false;
	}
	for (int i = 0; i < UI_PARTS; i++) {
		if (!ui_shows(content, (enum ui_part)i)) {
			continue;
		}
		window->panels[i] = panel_create(
			window->display, window->surface, (enum ui_part)i);
		if (!window->panels[i]) {
			return false;
		}
	}
	window->relayout = true;
	return true;
}

// a new panel position takes effect with the window's next commit
static bool place(struct window *window) {
	uint32_t scale = effective_scale(window);
	ui_set_scale(window->ui, scale);
	bool moved = false;
	for (int i = 0; i < UI_PARTS; i++) {
		struct panel *panel = window->panels[i];
		struct ui_rect rect;
		if (!panel) {
			continue;
		}
		if (!ui_place(window->ui->content, (enum ui_part)i,
			    window->shown_width, window->shown_height, scale,
			    &rect)) {
			panel_hide(panel);
		} else if (!panel_place(panel, &rect, scale, &moved)) {
			return false;
		}
	}
	if (moved) {
		wl_surface_commit(window->surface);
	}
	window->relayout = false;
	return true;
}

static bool render_parts(
	struct window *window, const struct ui_content *content, bool *ok) {
	*ok = (window->ui || create_ui(window, content)) &&
	      (!window->relayout || place(window));
	bool committed = false;
	for (int i = 0; *ok && i < UI_PARTS; i++) {
		if (!window->panels[i]) {
			continue;
		}
		enum panel_result result =
			panel_render(window->panels[i], window->ui);
		*ok = result != PANEL_FAILED;
		committed |= result == PANEL_COMMITTED;
	}
	return committed;
}

bool window_render_ui(struct window *window, const struct ui_content *content) {
	if (!(window->presented || window->scale_known) || !window->attached ||
		window->ui_failed || window->shown_width <= 0) {
		return false;
	}
	bool ok = true;
	bool committed = render_parts(window, content, &ok);
	if (!ok) {
		log_error("dropping the UI until the next size or scale "
			  "change; the background stays");
		drop_ui(window);
		window->ui_failed = true;
	}
	return committed;
}

void window_mark_dirty(struct window *window, enum ui_part part) {
	if (window->panels[part]) {
		window->panels[part]->dirty = true;
	}
}

void window_relayout(struct window *window) {
	window->relayout = true;
}

// pointer coordinates on a part are its logical pixels
enum ui_hit window_hit(const struct window *window,
	const struct wl_surface *surface, double x, double y, size_t *item) {
	for (int i = 0; window->ui && i < UI_PARTS; i++) {
		const struct panel *panel = window->panels[i];
		if (panel && !panel->hidden && panel->surface == surface) {
			return ui_hit(window->ui->content, (enum ui_part)i,
				&panel->rect, x, y, item);
		}
	}
	return UI_HIT_NONE;
}

// the UI and the roles go before their surface, the buffer after it
void window_destroy(struct window *window) {
	drop_ui(window);
	if (window->first_frame) {
		wl_callback_destroy(window->first_frame);
	}
	if (window->toplevel) {
		xdg_toplevel_destroy(window->toplevel);
	}
	if (window->xdg_surface) {
		xdg_surface_destroy(window->xdg_surface);
	}
	if (window->fractional) {
		wp_fractional_scale_v1_destroy(window->fractional);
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
