#include "wayland/pointer.h"

#include <stdbool.h>
#include <stdlib.h>
#include <wayland-client.h>

#include "cursor-shape-v1-client-protocol.h"
#include "input/input.h"
#include "log.h"
#include "wayland/display.h"
#include "wayland/window.h"

// evdev's BTN_LEFT, the code wl_pointer.button carries
enum { BUTTON_LEFT = 0x110 };

struct pointer {
	struct display *display;
	struct wl_pointer *wl;
	// NULL without wp_cursor_shape_manager_v1
	struct wp_cursor_shape_device_v1 *shape;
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

// the power buttons show a hover state and a tooltip; the rest only a shape
static void hover(struct pointer *pointer, enum ui_hit over, size_t item) {
	input_hover_power(pointer->display->input,
		over == UI_HIT_POWER ? (int)item : INPUT_HOVER_NONE);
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

static void pointer_enter(void *data, struct wl_pointer *wl, uint32_t serial,
	struct wl_surface *surface, wl_fixed_t x, wl_fixed_t y) {
	(void)wl;
	struct pointer *pointer = data;
	pointer->surface = surface;
	pointer->serial = serial;
	pointer->x = wl_fixed_to_double(x);
	pointer->y = wl_fixed_to_double(y);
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
// crossing a power button's
static void pointer_motion(void *data, struct wl_pointer *wl, uint32_t time,
	wl_fixed_t x, wl_fixed_t y) {
	(void)wl;
	(void)time;
	struct pointer *pointer = data;
	pointer->x = wl_fixed_to_double(x);
	pointer->y = wl_fixed_to_double(y);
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
	}
	wl_pointer_add_listener(wl, &pointer_listener, pointer);
	return pointer;
}

// the shape device goes before the pointer it was made for
void pointer_destroy(struct pointer *pointer) {
	if (!pointer) {
		return;
	}
	if (pointer->shape) {
		wp_cursor_shape_device_v1_destroy(pointer->shape);
	}
	release(pointer->wl);
	free(pointer);
}
