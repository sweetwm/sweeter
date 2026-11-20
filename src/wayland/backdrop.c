#include "wayland/backdrop.h"

#include <stdlib.h>
#include <wayland-client.h>

#include "app/worker.h"
#include "background/job.h"
#include "log.h"
#include "wayland/buffer.h"
#include "wayland/display.h"
#include "wayland/outputs.h"

_Static_assert(
	(int)BACKGROUND_TILES_MAX >= (int)OUTPUTS_MAX, "a tile per output");

struct backdrop {
	// in retired
	struct wl_list link;
	int32_t width;
	int32_t height;
	uint32_t scale;
	struct buffer *buffer;
	struct background_job job;
	// the pixels are final; never set after a failure
	bool ready;
	// with the worker, so neither the job nor the pixels may be touched
	bool working;
};

static void destroy(struct backdrop *backdrop) {
	if (backdrop) {
		frost_finish(&backdrop->job.frost);
		buffer_destroy(backdrop->buffer);
		free(backdrop);
	}
}

static void retire(struct backdrops *backdrops, struct backdrop *backdrop) {
	if (backdrop && backdrop->working) {
		wl_list_insert(&backdrops->retired, &backdrop->link);
	} else {
		destroy(backdrop);
	}
}

void backdrops_init(struct backdrops *backdrops) {
	*backdrops = (struct backdrops){0};
	wl_list_init(&backdrops->retired);
}

static bool same_tiles(const struct background_job *job,
	const struct background_tile *tiles, size_t count) {
	if (job->tile_count != count) {
		return false;
	}
	for (size_t i = 0; i < count; i++) {
		const struct background_tile *a = &job->tiles[i];
		const struct background_tile *b = &tiles[i];
		if (a->x != b->x || a->y != b->y || a->width != b->width ||
			a->height != b->height) {
			return false;
		}
	}
	return true;
}

static bool fits(const struct backdrop *backdrop, int32_t width, int32_t height,
	uint32_t scale, const struct background_tile *tiles, size_t tile_count,
	const struct frost_card *card) {
	return backdrop && backdrop->width == width &&
	       backdrop->height == height && backdrop->scale == scale &&
	       same_tiles(&backdrop->job, tiles, tile_count) &&
	       frost_card_equal(&backdrop->job.card, card);
}

void backdrops_want(struct backdrops *backdrops, const struct display *display,
	const struct config *config, struct worker *worker, int32_t width,
	int32_t height, uint32_t scale, const struct ui_rect *rects,
	size_t tile_count, const struct frost_card *card) {
	struct background_tile tiles[BACKGROUND_TILES_MAX];
	for (size_t i = 0; i < tile_count; i++) {
		tiles[i] = (struct background_tile){rects[i].x, rects[i].y,
			rects[i].width, rects[i].height};
	}
	if (fits(backdrops->wanted, width, height, scale, tiles, tile_count,
		    card)) {
		return;
	}
	if (backdrops->wanted != backdrops->shown) {
		retire(backdrops, backdrops->wanted);
	}
	backdrops->wanted = NULL;
	if (!worker || worker->fd < 0) {
		if (!backdrops->warned) {
			log_warn("no render worker; the background stays the "
				 "base colour");
		}
		backdrops->warned = true;
		return;
	}
	struct backdrop *backdrop = calloc(1, sizeof *backdrop);
	if (!backdrop) {
		log_error("out of memory allocating a background");
		return;
	}
	*backdrop = (struct backdrop){
		.width = width,
		.height = height,
		.scale = scale,
		.buffer = buffer_create(display->shm, width, height, true),
	};
	if (!backdrop->buffer) {
		free(backdrop);
		return;
	}
	struct cache_image image = {
		.pixels = backdrop->buffer->data,
		.width = width,
		.height = height,
		.stride = width * 4,
	};
	background_job_init(
		&backdrop->job, config, &image, tiles, tile_count, scale, card);
	backdrop->working = true;
	worker_submit(worker, &backdrop->job.base);
	backdrops->wanted = backdrop;
}

// until a new size's background is ready, the viewport stretches the old one
bool backdrops_show(struct backdrops *backdrops, struct wl_surface *surface) {
	struct backdrop *wanted = backdrops->wanted;
	if (!wanted || !wanted->ready || wanted == backdrops->shown) {
		return false;
	}
	wl_surface_attach(surface, wanted->buffer->wl, 0, 0);
	wl_surface_damage_buffer(surface, 0, 0, wanted->width, wanted->height);
	retire(backdrops, backdrops->shown);
	backdrops->shown = wanted;
	return true;
}

const struct frost *backdrops_frost(const struct backdrops *backdrops) {
	const struct backdrop *shown = backdrops->shown;
	return shown && shown->job.frost.image ? &shown->job.frost : NULL;
}

static void loaded(struct backdrops *backdrops, struct backdrop *backdrop) {
	const struct background_job *job = &backdrop->job;
	if (job->result == BACKGROUND_FAILED) {
		if (!backdrops->warned) {
			log_warn(
				"background %dx%d: %s; keeping the base colour",
				backdrop->width, backdrop->height, job->error);
		}
		backdrops->warned = true;
		return;
	}
	if (job->error[0] && !backdrops->cache_warned) {
		log_warn("background: %s", job->error);
		backdrops->cache_warned = true;
	}
	log_info("background %dx%d in %zu tile%s %s in %.1f ms",
		backdrop->width, backdrop->height, job->tile_count,
		job->tile_count == 1 ? "" : "s",
		job->result == BACKGROUND_CACHED ? "read from the cache"
						 : "drawn",
		job->elapsed_ms);
	backdrop->ready = true;
}

bool backdrops_collect(
	struct backdrops *backdrops, struct worker_job *job, bool *ready) {
	*ready = false;
	struct backdrop *backdrop = NULL;
	struct backdrop *next = NULL;
	wl_list_for_each_safe(backdrop, next, &backdrops->retired, link) {
		if (&backdrop->job.base == job) {
			wl_list_remove(&backdrop->link);
			destroy(backdrop);
			return true;
		}
	}
	backdrop = backdrops->wanted;
	if (!backdrop || &backdrop->job.base != job) {
		return false;
	}
	backdrop->working = false;
	loaded(backdrops, backdrop);
	*ready = backdrop->ready;
	return true;
}

void backdrops_finish(struct backdrops *backdrops) {
	if (backdrops->wanted != backdrops->shown) {
		destroy(backdrops->wanted);
	}
	destroy(backdrops->shown);
	struct backdrop *backdrop = NULL;
	struct backdrop *next = NULL;
	wl_list_for_each_safe(backdrop, next, &backdrops->retired, link) {
		wl_list_remove(&backdrop->link);
		destroy(backdrop);
	}
	backdrops_init(backdrops);
}
