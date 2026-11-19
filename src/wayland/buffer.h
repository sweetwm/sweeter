#ifndef SWEETGREET_WAYLAND_BUFFER_H
#define SWEETGREET_WAYLAND_BUFFER_H

#include "config/config.h"

struct wl_shm;

// one opaque pixel, for a viewport to stretch over the whole surface
struct wl_buffer *buffer_solid(struct wl_shm *shm, struct color color);

#endif
