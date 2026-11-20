#ifndef SWEETGREET_WAYLAND_BUFFER_H
#define SWEETGREET_WAYLAND_BUFFER_H

#include <cairo.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "config/config.h"

struct wl_shm;

// an ARGB8888 shm buffer, or XRGB8888 when opaque, that Cairo draws into
// directly
struct buffer {
	struct wl_buffer *wl;
	cairo_surface_t *cairo;
	void *data;
	size_t size;
	int32_t width;
	int32_t height;
	// attached and not yet released by the compositor
	bool busy;
};

// one opaque pixel, for a viewport to stretch over the whole surface
struct wl_buffer *buffer_solid(struct wl_shm *shm, struct color color);

struct buffer *buffer_create(
	struct wl_shm *shm, int32_t width, int32_t height, bool opaque);

void buffer_destroy(struct buffer *buffer);

#endif
