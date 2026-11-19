#include "wayland/seat.h"

#include <stdbool.h>
#include <stdlib.h>
#include <wayland-client.h>

#include "input/keyboard.h"
#include "log.h"
#include "wayland/display.h"
#include "wayland/pointer.h"

static void update_pointer(struct seat *seat, bool has) {
	if (has && !seat->pointer) {
		struct wl_pointer *proxy = wl_seat_get_pointer(seat->wl);
		seat->pointer =
			proxy ? pointer_create(seat->display, proxy) : NULL;
		if (!seat->pointer) {
			log_warn("failed to get a seat's pointer");
		}
	} else if (!has && seat->pointer) {
		pointer_destroy(seat->pointer);
		seat->pointer = NULL;
	}
}

// a seat without its keyboard is logged, and another seat may still type
static void seat_capabilities(
	void *data, struct wl_seat *wl, uint32_t capabilities) {
	struct seat *seat = data;
	bool keyboard = capabilities & WL_SEAT_CAPABILITY_KEYBOARD;
	if (keyboard && !seat->keyboard) {
		struct wl_keyboard *proxy = wl_seat_get_keyboard(wl);
		seat->keyboard =
			proxy ? keyboard_create(seat->display->input, proxy)
			      : NULL;
		if (!seat->keyboard) {
			log_error("failed to get a seat's keyboard");
		}
	} else if (!keyboard && seat->keyboard) {
		keyboard_destroy(seat->keyboard);
		seat->keyboard = NULL;
	}
	update_pointer(seat, capabilities & WL_SEAT_CAPABILITY_POINTER);
}

static void seat_name(void *data, struct wl_seat *wl, const char *name) {
	(void)data;
	(void)wl;
	(void)name;
}

static const struct wl_seat_listener seat_listener = {
	.capabilities = seat_capabilities,
	.name = seat_name,
};

static void release(struct wl_seat *wl) {
	if (wl_seat_get_version(wl) >= WL_SEAT_RELEASE_SINCE_VERSION) {
		wl_seat_release(wl);
	} else {
		wl_seat_destroy(wl);
	}
}

struct seat *seat_create(
	struct display *display, struct wl_seat *wl, uint32_t global) {
	struct seat *seat = calloc(1, sizeof *seat);
	if (!seat) {
		log_error("out of memory allocating a seat");
		release(wl);
		return NULL;
	}
	*seat = (struct seat){
		.display = display,
		.wl = wl,
		.global = global,
	};
	wl_seat_add_listener(wl, &seat_listener, seat);
	return seat;
}

void seat_destroy(struct seat *seat) {
	if (!seat) {
		return;
	}
	keyboard_destroy(seat->keyboard);
	pointer_destroy(seat->pointer);
	release(seat->wl);
	free(seat);
}
