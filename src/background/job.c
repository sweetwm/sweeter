#include "background/job.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "background/draw.h"
#include "background/wallpaper.h"
#include "fs/file.h"
#include "image/image.h"

static void add_color(struct cache_key *key, struct color c) {
	cache_key_add(key, (uint32_t)c.red << 24 | (uint32_t)c.green << 16 |
				   (uint32_t)c.blue << 8 | c.alpha);
}

static void add_int(struct cache_key *key, int32_t value) {
	cache_key_add(key, (uint32_t)value);
}

// blur is in logical pixels, so only a blurred image depends on the scale
static void add_image(struct cache_key *key, const struct config *config,
	uint32_t scale, const struct stat *file) {
	const struct config_image *image = &config->background.image;
	add_color(key, config->background.color);
	// the inode already tells files apart
	cache_key_add_u64(key, cache_hash(image->path, strlen(image->path)));
	cache_key_add_file(key, file);
	add_int(key, (int32_t)image->fit);
	add_int(key, image->dim);
	add_int(key, image->blur);
	cache_key_add(key, image->blur > 0 ? scale : 0);
}

// a layered background adds its base, then its blobs
static void add_mode(struct cache_key *key, const struct config *config,
	enum background_mode mode) {
	const struct config_gradient *g = &config->background.gradient;
	const struct config_radial *r = &config->background.radial;
	add_int(key, (int32_t)mode);
	switch (mode) {
	case BACKGROUND_SOLID:
		add_color(key, config->background.color);
		break;
	case BACKGROUND_GRADIENT:
		add_color(key, g->top_left);
		add_color(key, g->top_right);
		add_color(key, g->bottom_left);
		add_color(key, g->bottom_right);
		break;
	case BACKGROUND_RADIAL:
		add_color(key, r->center);
		add_color(key, r->edge);
		add_int(key, r->center_x);
		add_int(key, r->center_y);
		add_int(key, r->radius);
		break;
	case BACKGROUND_LAYERED:
	case BACKGROUND_IMAGE:
		break;
	}
}

void background_key(const struct config *config, int32_t width, int32_t height,
	uint32_t scale, const struct stat *file, struct cache_key *key) {
	*key = (struct cache_key){0};
	add_int(key, width);
	add_int(key, height);
	enum background_mode mode = config->background.mode;
	if (mode == BACKGROUND_IMAGE) {
		add_int(key, (int32_t)mode);
		add_image(key, config, scale, file);
		return;
	}
	if (mode != BACKGROUND_LAYERED) {
		add_mode(key, config, mode);
		return;
	}
	add_int(key, (int32_t)mode);
	add_mode(key, config, config->background.layered.base);
	add_int(key, config->background.layered.blob_count);
	for (int32_t i = 0; i < config->background.layered.blob_count; i++) {
		const struct config_blob *blob =
			&config->background.layered.blob[i];
		add_color(key, blob->color);
		add_int(key, blob->x);
		add_int(key, blob->y);
		add_int(key, blob->size);
	}
}

static double now_ms(void) {
	struct timespec now = {0};
	clock_gettime(CLOCK_MONOTONIC, &now);
	return (double)now.tv_sec * 1e3 + (double)now.tv_nsec / 1e6;
}

// the image is opened once, so its key and its pixels come from one file
static bool open_image(const struct config *config, int *fd, struct stat *file,
	char *error, size_t error_size) {
	const char *path = config->background.image.path;
	if (!path[0]) {
		snprintf(error, error_size, "background.image.path is empty");
		return false;
	}
	enum file_result result =
		file_open(path, IMAGE_FILE_MAX, fd, file, error, error_size);
	if (result == FILE_MISSING) {
		snprintf(error, error_size, "no such file");
	}
	return result == FILE_OK;
}

// fd is the open image, or -1 for a generated background
static bool draw(const struct config *config, uint32_t scale, int fd,
	const struct stat *file, cairo_surface_t *target, char *error,
	size_t error_size) {
	if (fd < 0) {
		if (!background_draw(config, target)) {
			snprintf(error, error_size, "failed to draw it");
			return false;
		}
		return true;
	}
	char *data = NULL;
	size_t length = 0;
	bool ok = file_read_open(fd, file, &data, &length, error, error_size) ==
			  FILE_OK &&
		  wallpaper_draw((const unsigned char *)data, length, config,
			  scale, target, error, error_size);
	free(data);
	return ok;
}

// a solid colour draws faster than any read
static bool cacheable(const struct config *config) {
	return config->background.mode != BACKGROUND_SOLID;
}

static void save(struct background_job *job, int dir) {
	char error[BACKGROUND_ERROR_SIZE];
	if (!cache_write(dir, &job->key, &job->image, error, sizeof error)) {
		snprintf(job->error, sizeof job->error, "%s", error);
	}
}

static enum background_result load(
	struct background_job *job, int fd, const struct stat *file) {
	const struct config *config = job->config;
	cairo_surface_t *surface = cairo_image_surface_create_for_data(
		job->image.pixels, CAIRO_FORMAT_RGB24, job->image.width,
		job->image.height, job->image.stride);
	enum background_result result = BACKGROUND_FAILED;
	int dir = -1;
	enum cache_result cached = CACHE_FAILED;
	if (cacheable(config)) {
		background_key(config, job->image.width, job->image.height,
			job->scale, fd >= 0 ? file : NULL, &job->key);
		dir = cache_open(
			config->state.dir, job->error, sizeof job->error);
	}
	if (dir >= 0) {
		cached = cache_read(dir, &job->key, &job->image, job->error,
			sizeof job->error);
	}
	if (cached == CACHE_HIT) {
		result = BACKGROUND_CACHED;
		cairo_surface_mark_dirty(surface);
	} else if (draw(config, job->scale, fd, file, surface, job->error,
			   sizeof job->error)) {
		result = BACKGROUND_DRAWN;
		// saved before the shadows go onto the pixels
		if (dir >= 0 && cached != CACHE_FAILED) {
			save(job, dir);
		}
	}
	if (dir >= 0) {
		close(dir);
	}
	// the background stands without them
	if (result != BACKGROUND_FAILED &&
		!frost_apply(surface, &job->card, &job->frost)) {
		snprintf(job->error, sizeof job->error,
			"out of memory for the card's frost");
	}
	cairo_surface_destroy(surface);
	return result;
}

static void run(struct worker_job *base) {
	struct background_job *job = (struct background_job *)base;
	double start = now_ms();
	int fd = -1;
	struct stat file = {0};
	if (job->config->background.mode != BACKGROUND_IMAGE ||
		open_image(job->config, &fd, &file, job->error,
			sizeof job->error)) {
		job->result = load(job, fd, &file);
	}
	if (fd >= 0) {
		close(fd);
	}
	job->elapsed_ms = now_ms() - start;
}

void background_job_init(struct background_job *job,
	const struct config *config, const struct cache_image *image,
	uint32_t scale, const struct frost_card *card) {
	*job = (struct background_job){
		.base = {.run = run},
		.config = config,
		.scale = scale,
		.image = *image,
		.card = *card,
		.result = BACKGROUND_FAILED,
	};
}

bool background_paint(const struct config *config, uint32_t scale,
	const struct frost_card *card, cairo_surface_t *target,
	struct frost *frost, char *error, size_t error_size) {
	*frost = (struct frost){0};
	int fd = -1;
	struct stat file = {0};
	bool ok = (config->background.mode != BACKGROUND_IMAGE ||
			  open_image(config, &fd, &file, error, error_size)) &&
		  draw(config, scale, fd, &file, target, error, error_size);
	if (fd >= 0) {
		close(fd);
	}
	if (ok && !frost_apply(target, card, frost)) {
		snprintf(error, error_size, "out of memory for the frost");
		ok = false;
	}
	return ok;
}
