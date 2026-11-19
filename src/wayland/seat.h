#ifndef SWEETGREET_WAYLAND_SEAT_H
#define SWEETGREET_WAYLAND_SEAT_H

#include <stdint.h>
#include <wayland-util.h>

struct input;
struct keyboard;
struct wl_seat;

struct seat {
	struct wl_list link;
	struct input *input;
	struct wl_seat *wl;
	// the registry name, matched against global_remove
	uint32_t global;
	struct keyboard *keyboard;
};

// takes ownership of wl, released on failure
struct seat *seat_create(
	struct input *input, struct wl_seat *wl, uint32_t global);

void seat_destroy(struct seat *seat);

#endif
