#include "wayland/pointer.h"

#include <stdbool.h>
#include <stdlib.h>
#include <wayland-client.h>

#include "cursor-shape-v1-client-protocol.h"
#include "input/input.h"
#include "log.h"
#include "viewporter-client-protocol.h"
#include "wayland/buffer.h"
#include "wayland/display.h"
#include "wayland/scale.h"
#include "wayland/window.h"

// evdev's BTN_LEFT, the code wl_pointer.button carries
enum { BUTTON_LEFT = 0x110 };

struct pointer {
	struct display *display;
	struct wl_pointer *wl;
	// NULL without wp_cursor_shape_manager_v1
	struct wp_cursor_shape_device_v1 *shape;
	// our own arrow, only without shapes
	struct wl_surface *cursor;
	struct wp_viewport *cursor_viewport;
	struct buffer *cursor_buffer;
	uint32_t cursor_zoom;
	uint32_t cursor_scale;
	struct wl_surface *surface;
	uint32_t serial;
	double x;
	double y;
	enum ui_hit over;
};

static enum ui_hit hit(const struct pointer *pointer, size_t *item) {
	const struct window *window = pointer->display->window;
	if (!pointer->surface || !window) {
		return UI_HIT_NONE;
	}
	return window_hit(
		window, pointer->surface, pointer->x, pointer->y, item);
}

// the selector, the avatars and the power buttons light up, a menu row
// takes the highlight; the rest show only a shape
static void hover(struct pointer *pointer, enum ui_hit over, size_t item) {
	struct input *input = pointer->display->input;
	input_hover_session(input, over == UI_HIT_SELECTOR);
	input_hover_user(
		input, over == UI_HIT_USER ? (int)item : INPUT_HOVER_NONE);
	input_hover_power(
		input, over == UI_HIT_POWER ? (int)item : INPUT_HOVER_NONE);
	if (over == UI_HIT_MENU_ITEM) {
		input_hover_menu(input, item);
	}
}

static void set_shape(struct pointer *pointer, enum ui_hit over) {
	pointer->over = over;
	if (pointer->shape) {
		wp_cursor_shape_device_v1_set_shape(pointer->shape,
			pointer->serial,
			over != UI_HIT_NONE && over != UI_HIT_MENU
				? WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_POINTER
				: WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_DEFAULT);
	}
}

// the old buffer goes once the new one is committed in its place
static bool draw_cursor(struct pointer *pointer, const struct window *window) {
	const struct ui_view *view = &window->view;
	int32_t size = ui_cursor().size;
	int32_t side = scale_physical(view->scale, size);
	struct buffer *buffer =
		buffer_create(pointer->display->shm, side, side, false);
	if (!buffer) {
		return false;
	}
	cairo_t *cr = cairo_create(buffer->cairo);
	ui_draw_cursor(cr, window->ui->content->config, view->scale);
	cairo_destroy(cr);
	cairo_surface_flush(buffer->cairo);
	int32_t logical = scale_physical(view->zoom, size);
	wp_viewport_set_destination(pointer->cursor_viewport, logical, logical);
	wl_surface_attach(pointer->cursor, buffer->wl, 0, 0);
	wl_surface_damage(pointer->cursor, 0, 0, INT32_MAX, INT32_MAX);
	wl_surface_commit(pointer->cursor);
	buffer_destroy(pointer->cursor_buffer);
	pointer->cursor_buffer = buffer;
	pointer->cursor_zoom = view->zoom;
	pointer->cursor_scale = view->scale;
	return true;
}

// cage draws a 24 px cursor at any zoom
static void show_cursor(struct pointer *pointer, bool entered) {
	const struct window *window = pointer->display->window;
	if (!pointer->cursor || !pointer->surface || !window || !window->ui ||
		!window->view.zoom) {
		return;
	}
	bool stale = window->view.zoom != pointer->cursor_zoom ||
		     window->view.scale != pointer->cursor_scale;
	if (stale && !draw_cursor(pointer, window)) {
		// once per zoom, not on every motion
		log_warn("failed to draw the cursor; the compositor's stays");
		pointer->cursor_zoom = window->view.zoom;
		pointer->cursor_scale = window->view.scale;
		return;
	}
	// a new enter serial, or a new size and tip, needs set_cursor again
	if ((stale || entered) && pointer->cursor_buffer) {
		int32_t tip =
			scale_physical(window->view.zoom, ui_cursor().tip);
		wl_pointer_set_cursor(pointer->wl, pointer->serial,
			pointer->cursor, tip, tip);
	}
}

static void pointer_enter(void *data, struct wl_pointer *wl, uint32_t serial,
	struct wl_surface *surface, wl_fixed_t x, wl_fixed_t y) {
	(void)wl;
	struct pointer *pointer = data;
	pointer->surface = surface;
	pointer->serial = serial;
	pointer->x = wl_fixed_to_double(x);
	pointer->y = wl_fixed_to_double(y);
	show_cursor(pointer, true);
	size_t item = 0;
	enum ui_hit over = hit(pointer, &item);
	set_shape(pointer, over);
	hover(pointer, over, item);
}

static void pointer_leave(void *data, struct wl_pointer *wl, uint32_t serial,
	struct wl_surface *surface) {
	(void)wl;
	(void)serial;
	(void)surface;
	struct pointer *pointer = data;
	pointer->surface = NULL;
	pointer->over = UI_HIT_NONE;
	hover(pointer, UI_HIT_NONE, 0);
}

// the shape changes only on crossing a control's edge, the hover state on
// crossing a lit control's
static void pointer_motion(void *data, struct wl_pointer *wl, uint32_t time,
	wl_fixed_t x, wl_fixed_t y) {
	(void)wl;
	(void)time;
	struct pointer *pointer = data;
	pointer->x = wl_fixed_to_double(x);
	pointer->y = wl_fixed_to_double(y);
	show_cursor(pointer, false);
	size_t item = 0;
	enum ui_hit over = hit(pointer, &item);
	if (over != pointer->over) {
		set_shape(pointer, over);
	}
	hover(pointer, over, item);
}

static void pointer_button(void *data, struct wl_pointer *wl, uint32_t serial,
	uint32_t time, uint32_t button, uint32_t state) {
	(void)wl;
	(void)serial;
	(void)time;
	struct pointer *pointer = data;
	struct input *input = pointer->display->input;
	if (state != WL_POINTER_BUTTON_STATE_PRESSED || button != BUTTON_LEFT) {
		return;
	}
	size_t item = 0;
	enum ui_hit over = hit(pointer, &item);
	// a press anywhere else closes the menu, as Escape does
	switch (over) {
	case UI_HIT_EYE:
		input_close_menu(input);
		input_toggle_reveal(input);
		break;
	case UI_HIT_SUBMIT:
		input_submit(input);
		break;
	case UI_HIT_SELECTOR:
		input_toggle_menu(input);
		break;
	case UI_HIT_MENU_ITEM:
		input_choose(input, item);
		break;
	case UI_HIT_USER:
		input_close_menu(input);
		input_pick_user(input, item);
		break;
	case UI_HIT_POWER:
		input_close_menu(input);
		input_press_power(input, item);
		break;
	case UI_HIT_NONE:
		input_close_menu(input);
		break;
	case UI_HIT_MENU:
		break;
	}
}

static void pointer_axis(void *data, struct wl_pointer *wl, uint32_t time,
	uint32_t axis, wl_fixed_t value) {
	(void)data;
	(void)wl;
	(void)time;
	(void)axis;
	(void)value;
}

static void pointer_frame(void *data, struct wl_pointer *wl) {
	(void)data;
	(void)wl;
}

static void pointer_axis_source(
	void *data, struct wl_pointer *wl, uint32_t source) {
	(void)data;
	(void)wl;
	(void)source;
}

static void pointer_axis_stop(
	void *data, struct wl_pointer *wl, uint32_t time, uint32_t axis) {
	(void)data;
	(void)wl;
	(void)time;
	(void)axis;
}

static void pointer_axis_discrete(
	void *data, struct wl_pointer *wl, uint32_t axis, int32_t discrete) {
	(void)data;
	(void)wl;
	(void)axis;
	(void)discrete;
}

// every event up to version 7, the highest wl_seat this code binds
static const struct wl_pointer_listener pointer_listener = {
	.enter = pointer_enter,
	.leave = pointer_leave,
	.motion = pointer_motion,
	.button = pointer_button,
	.axis = pointer_axis,
	.frame = pointer_frame,
	.axis_source = pointer_axis_source,
	.axis_stop = pointer_axis_stop,
	.axis_discrete = pointer_axis_discrete,
};

static void release(struct wl_pointer *wl) {
	if (wl_pointer_get_version(wl) >= WL_POINTER_RELEASE_SINCE_VERSION) {
		wl_pointer_release(wl);
	} else {
		wl_pointer_destroy(wl);
	}
}

struct pointer *pointer_create(struct display *display, struct wl_pointer *wl) {
	struct pointer *pointer = calloc(1, sizeof *pointer);
	if (!pointer) {
		release(wl);
		return NULL;
	}
	*pointer = (struct pointer){.display = display, .wl = wl};
	if (display->cursor_shape) {
		pointer->shape = wp_cursor_shape_manager_v1_get_pointer(
			display->cursor_shape, wl);
		// the compositor's cursor stays, which is fine
		if (!pointer->shape) {
			log_warn("failed to get a cursor shape device");
		}
	} else {
		pointer->cursor =
			wl_compositor_create_surface(display->compositor);
		pointer->cursor_viewport =
			pointer->cursor
				? wp_viewporter_get_viewport(
					  display->viewporter, pointer->cursor)
				: NULL;
		// the compositor's cursor stays, which is fine
		if (!pointer->cursor_viewport) {
			log_warn("failed to create a cursor surface");
			if (pointer->cursor) {
				wl_surface_destroy(pointer->cursor);
				pointer->cursor = NULL;
			}
		}
	}
	wl_pointer_add_listener(wl, &pointer_listener, pointer);
	return pointer;
}

// the shape device and the cursor go before the pointer they were made for,
// the cursor's buffer after its surface
void pointer_destroy(struct pointer *pointer) {
	if (!pointer) {
		return;
	}
	if (pointer->shape) {
		wp_cursor_shape_device_v1_destroy(pointer->shape);
	}
	if (pointer->cursor_viewport) {
		wp_viewport_destroy(pointer->cursor_viewport);
	}
	if (pointer->cursor) {
		wl_surface_destroy(pointer->cursor);
	}
	buffer_destroy(pointer->cursor_buffer);
	release(pointer->wl);
	free(pointer);
}
