#ifndef SWEETGREET_BACKGROUND_FROST_H
#define SWEETGREET_BACKGROUND_FROST_H

#include <cairo.h>
#include <stdbool.h>
#include <stdint.h>

// physical pixels
struct frost_shadow {
	double offset;
	double sigma;
	double alpha;
};

struct frost_card {
	int32_t x;
	int32_t y;
	int32_t width;
	int32_t height;
	double radius;
	double avatar_x;
	double avatar_y;
	double avatar_radius;
	// the frost's blur
	double sigma;
	struct frost_shadow card_shadow;
	struct frost_shadow avatar_shadow;
};

// the background blurred under the card, the avatar's shadow on it
struct frost {
	struct frost_card card;
	cairo_surface_t *image;
	int32_t x;
	int32_t y;
};

bool frost_card_equal(const struct frost_card *a, const struct frost_card *b);

// the frost from target, then the shadows onto target around the card
bool frost_apply(cairo_surface_t *target, const struct frost_card *card,
	struct frost *frost);

void frost_finish(struct frost *frost);

#endif
