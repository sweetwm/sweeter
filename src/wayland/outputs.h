#ifndef SWEETGREET_WAYLAND_OUTPUTS_H
#define SWEETGREET_WAYLAND_OUTPUTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ui/ui.h"

struct wl_output;
struct wl_registry;

enum {
	OUTPUTS_MAX = 16,
	OUTPUT_NAME_SIZE = 64,
};

struct output {
	struct wl_output *wl;
	struct zxdg_output_v1 *xdg;
	uint32_t global;
	struct ui_rect rect;
	// one plain line, such as HDMI-A-1
	char name[OUTPUT_NAME_SIZE];
	// the window is on it
	bool entered;
	// its first wl_output.done came, so its place and name are known
	bool done;
};

struct outputs {
	// optional; without it the UI uses the whole window
	struct zxdg_output_manager_v1 *manager;
	struct output list[OUTPUTS_MAX];
	size_t count;
	bool lid_closed;
	// changes with every event, so the window places its parts again
	uint32_t generation;
};

void outputs_add(struct outputs *outputs, struct wl_registry *registry,
	uint32_t name, uint32_t version);

void outputs_add_manager(struct outputs *outputs, struct wl_registry *registry,
	uint32_t name, uint32_t version);

// true when the global was an output
bool outputs_remove(struct outputs *outputs, uint32_t name);

void outputs_enter(
	struct outputs *outputs, const struct wl_output *wl, bool entered);

const char *outputs_area(const struct outputs *outputs, const char *main,
	int32_t width, int32_t height, uint32_t scale, struct ui_rect *area);

// every bound output has sent its first done
bool outputs_settled(const struct outputs *outputs);

// true when it changed, which counts as an output event
bool outputs_set_lid(struct outputs *outputs, bool closed);

size_t outputs_tiles(const struct outputs *outputs, int32_t width,
	int32_t height, uint32_t scale, struct ui_rect tiles[OUTPUTS_MAX]);

void outputs_destroy(struct outputs *outputs);

#endif
