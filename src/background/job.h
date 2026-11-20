#ifndef SWEETGREET_BACKGROUND_JOB_H
#define SWEETGREET_BACKGROUND_JOB_H

#include <cairo.h>
#include <stdbool.h>
#include <sys/stat.h>

#include "app/worker.h"
#include "background/frost.h"
#include "cache/cache.h"
#include "config/config.h"

enum {
	BACKGROUND_ERROR_SIZE = 256,
	BACKGROUND_TILES_MAX = 16,
};

// one output's part of the image, physical pixels; tiles never overlap
struct background_tile {
	int32_t x;
	int32_t y;
	int32_t width;
	int32_t height;
};

enum background_result {
	BACKGROUND_FAILED,
	BACKGROUND_CACHED,
	BACKGROUND_DRAWN,
};

struct background_job {
	struct worker_job base;
	const struct config *config;
	uint32_t scale;
	struct cache_image image;
	struct background_tile tiles[BACKGROUND_TILES_MAX];
	size_t tile_count;
	struct frost_card card;
	struct frost frost;
	enum background_result result;
	// worker time for all of it
	double elapsed_ms;
	char error[BACKGROUND_ERROR_SIZE];
};

void background_key(const struct config *config, int32_t width, int32_t height,
	uint32_t scale, const struct stat *file, struct cache_key *key);

// main thread, config and the pixels must outlive the job; each tile is
// drawn on its own, and tiles of one size share one drawing
void background_job_init(struct background_job *job,
	const struct config *config, const struct cache_image *image,
	const struct background_tile *tiles, size_t tile_count, uint32_t scale,
	const struct frost_card *card);

// the same without the cache, on the calling thread, as the preview does;
// target is RGB24
bool background_paint(const struct config *config, uint32_t scale,
	const struct frost_card *card, cairo_surface_t *target,
	struct frost *frost, char *error, size_t error_size);

#endif
