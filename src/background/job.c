#include "background/job.h"

#include <assert.h>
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

// the image is opened once, so its key and its pixels come from one file,
// and read once for every tile that draws it
struct source {
	int fd;
	struct stat file;
	char *data;
	size_t length;
};

static bool open_image(const struct config *config, struct source *source,
	char *error, size_t error_size) {
	const char *path = config->background.image.path;
	if (!path[0]) {
		snprintf(error, error_size, "background.image.path is empty");
		return false;
	}
	enum file_result result = file_open(path, IMAGE_FILE_MAX, &source->fd,
		&source->file, error, error_size);
	if (result == FILE_MISSING) {
		snprintf(error, error_size, "no such file");
	}
	return result == FILE_OK;
}

static bool open_source(const struct config *config, struct source *source,
	char *error, size_t error_size) {
	*source = (struct source){.fd = -1};
	return config->background.mode != BACKGROUND_IMAGE ||
	       open_image(config, source, error, error_size);
}

static void close_source(struct source *source) {
	if (source->fd >= 0) {
		close(source->fd);
	}
	free(source->data);
}

// fd is -1 for a generated background
static bool draw(const struct config *config, uint32_t scale,
	struct source *source, cairo_surface_t *target, char *error,
	size_t error_size) {
	if (source->fd < 0) {
		if (!background_draw(config, target)) {
			snprintf(error, error_size, "failed to draw it");
			return false;
		}
		return true;
	}
	if (!source->data &&
		file_read_open(source->fd, &source->file, &source->data,
			&source->length, error, error_size) != FILE_OK) {
		return false;
	}
	return wallpaper_draw((const unsigned char *)source->data,
		source->length, config, scale, target, error, error_size);
}

// a solid colour draws faster than any read
static bool cacheable(const struct config *config) {
	return config->background.mode != BACKGROUND_SOLID;
}

static struct cache_image tile_image(
	const struct cache_image *image, const struct background_tile *tile) {
	return (struct cache_image){
		.pixels = (unsigned char *)image->pixels +
			  (size_t)tile->y * (size_t)image->stride +
			  (size_t)tile->x * 4,
		.width = tile->width,
		.height = tile->height,
		.stride = image->stride,
	};
}

static void copy_tile(
	const struct cache_image *from, const struct cache_image *to) {
	for (int32_t y = 0; y < to->height; y++) {
		memcpy((unsigned char *)to->pixels + (size_t)y * to->stride,
			(const unsigned char *)from->pixels +
				(size_t)y * from->stride,
			(size_t)to->width * 4);
	}
}

static enum background_result load_tile(struct background_job *job, int dir,
	struct source *source, const struct cache_image *tile) {
	struct cache_key key;
	enum cache_result cached = CACHE_FAILED;
	if (dir >= 0) {
		background_key(job->config, tile->width, tile->height,
			job->scale, source->fd >= 0 ? &source->file : NULL,
			&key);
		cached = cache_read(
			dir, &key, tile, job->error, sizeof job->error);
	}
	if (cached == CACHE_HIT) {
		return BACKGROUND_CACHED;
	}
	cairo_surface_t *surface = cairo_image_surface_create_for_data(
		tile->pixels, CAIRO_FORMAT_RGB24, tile->width, tile->height,
		tile->stride);
	bool drawn = draw(job->config, job->scale, source, surface, job->error,
		sizeof job->error);
	cairo_surface_destroy(surface);
	if (!drawn) {
		return BACKGROUND_FAILED;
	}
	// saved before the shadows go onto the pixels
	char error[BACKGROUND_ERROR_SIZE];
	if (cached != CACHE_FAILED &&
		!cache_write(dir, &key, tile, error, sizeof error)) {
		snprintf(job->error, sizeof job->error, "%s", error);
	}
	return BACKGROUND_DRAWN;
}

// the first earlier tile of the same size, else index itself
static size_t twin_of(const struct background_job *job, size_t index) {
	const struct background_tile *tile = &job->tiles[index];
	for (size_t i = 0; i < index; i++) {
		if (job->tiles[i].width == tile->width &&
			job->tiles[i].height == tile->height) {
			return i;
		}
	}
	return index;
}

static enum background_result load_tiles(
	struct background_job *job, struct source *source) {
	int dir = -1;
	if (cacheable(job->config)) {
		dir = cache_open(
			job->config->state.dir, job->error, sizeof job->error);
	}
	enum background_result result = BACKGROUND_CACHED;
	for (size_t i = 0; i < job->tile_count && result != BACKGROUND_FAILED;
		i++) {
		struct cache_image tile =
			tile_image(&job->image, &job->tiles[i]);
		size_t twin = twin_of(job, i);
		if (twin < i) {
			struct cache_image from =
				tile_image(&job->image, &job->tiles[twin]);
			copy_tile(&from, &tile);
			continue;
		}
		enum background_result loaded =
			load_tile(job, dir, source, &tile);
		result = loaded == BACKGROUND_CACHED ? result : loaded;
	}
	if (dir >= 0) {
		close(dir);
	}
	return result;
}

static void run(struct worker_job *base) {
	struct background_job *job = (struct background_job *)base;
	double start = now_ms();
	struct source source;
	if (open_source(job->config, &source, job->error, sizeof job->error)) {
		job->result = load_tiles(job, &source);
	}
	close_source(&source);
	cairo_surface_t *surface = cairo_image_surface_create_for_data(
		job->image.pixels, CAIRO_FORMAT_RGB24, job->image.width,
		job->image.height, job->image.stride);
	// the background stands without them
	if (job->result != BACKGROUND_FAILED &&
		!frost_apply(surface, &job->card, &job->frost)) {
		snprintf(job->error, sizeof job->error,
			"out of memory for the card's frost");
	}
	cairo_surface_destroy(surface);
	job->elapsed_ms = now_ms() - start;
}

void background_job_init(struct background_job *job,
	const struct config *config, const struct cache_image *image,
	const struct background_tile *tiles, size_t tile_count, uint32_t scale,
	const struct frost_card *card) {
	assert(tile_count > 0 && tile_count <= BACKGROUND_TILES_MAX);
	*job = (struct background_job){
		.base = {.run = run},
		.config = config,
		.scale = scale,
		.image = *image,
		.tile_count = tile_count,
		.card = *card,
		.result = BACKGROUND_FAILED,
	};
	for (size_t i = 0; i < tile_count; i++) {
		const struct background_tile *t = &tiles[i];
		assert(t->x >= 0 && t->y >= 0 && t->width > 0 &&
			t->height > 0 && t->x <= image->width - t->width &&
			t->y <= image->height - t->height);
		job->tiles[i] = *t;
	}
}

bool background_paint(const struct config *config, uint32_t scale,
	const struct frost_card *card, cairo_surface_t *target,
	struct frost *frost, char *error, size_t error_size) {
	*frost = (struct frost){0};
	struct source source;
	bool ok = open_source(config, &source, error, error_size) &&
		  draw(config, scale, &source, target, error, error_size);
	close_source(&source);
	if (ok && !frost_apply(target, card, frost)) {
		snprintf(error, error_size, "out of memory for the frost");
		ok = false;
	}
	return ok;
}
