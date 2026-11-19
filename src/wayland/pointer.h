#ifndef SWEETGREET_WAYLAND_POINTER_H
#define SWEETGREET_WAYLAND_POINTER_H

struct display;
struct pointer;
struct wl_pointer;

// takes ownership of wl, released on failure
struct pointer *pointer_create(struct display *display, struct wl_pointer *wl);

void pointer_destroy(struct pointer *pointer);

#endif
