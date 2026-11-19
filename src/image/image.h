#ifndef SWEETGREET_IMAGE_IMAGE_H
#define SWEETGREET_IMAGE_IMAGE_H

#include <cairo.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
	IMAGE_FILE_MAX = 64 * 1024 * 1024,
	IMAGE_SIDE_MAX = 32767,
	IMAGE_PIXELS_MAX = 1 << 25,
};

// the size from a PNG's signature and IHDR chunk, without checking limits
bool image_png_size(const unsigned char *data, size_t length, uint32_t *width,
	uint32_t *height);

// within the side and pixel limits every decode checks
bool image_fits(uint32_t width, uint32_t height);

// a PNG, its header checked against the limits before anything is decoded
cairo_surface_t *image_decode(const unsigned char *data, size_t length,
	char *error, size_t error_size);

#endif
