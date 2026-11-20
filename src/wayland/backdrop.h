#ifndef SWEETGREET_WAYLAND_BACKDROP_H
#define SWEETGREET_WAYLAND_BACKDROP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <wayland-util.h>

#include "background/frost.h"

struct backdrop;
struct config;
struct display;
struct ui_rect;
struct worker;
struct worker_job;
struct wl_surface;

struct backdrops {
	struct backdrop *wanted;
	struct backdrop *shown;
	struct wl_list retired;
	bool warned;
	bool cache_warned;
};

void backdrops_init(struct backdrops *backdrops);

// starts a job unless the wanted one already fits; sizes and tiles are
// physical
void backdrops_want(struct backdrops *backdrops, const struct display *display,
	const struct config *config, struct worker *worker, int32_t width,
	int32_t height, uint32_t scale, const struct ui_rect *tiles,
	size_t tile_count, const struct frost_card *card);

// attaches the wanted background once ready, true when the surface needs
// a commit
bool backdrops_show(struct backdrops *backdrops, struct wl_surface *surface);

// the frost of the background on screen, NULL without one
const struct frost *backdrops_frost(const struct backdrops *backdrops);

bool backdrops_collect(
	struct backdrops *backdrops, struct worker_job *job, bool *ready);

// only once the worker has stopped
void backdrops_finish(struct backdrops *backdrops);

#endif
