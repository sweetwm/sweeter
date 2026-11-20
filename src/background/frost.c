#include "background/frost.h"

#include <math.h>
#include <stddef.h>

#include "background/blur.h"

struct box {
	int32_t x;
	int32_t y;
	int32_t width;
	int32_t height;
};

// a Gaussian is all but gone three sigmas out
static int32_t reach(double sigma) {
	return (int32_t)ceil(3 * sigma);
}

static int32_t clamp(int32_t value, int32_t low, int32_t high) {
	return value < low ? low : value > high ? high : value;
}

// the box grown by margin, inside a target this size
static bool grow(struct box in, int32_t margin, int32_t width, int32_t height,
	struct box *out) {
	int32_t left = clamp(in.x - margin, 0, width);
	int32_t top = clamp(in.y - margin, 0, height);
	int32_t right = clamp(in.x + in.width + margin, 0, width);
	int32_t bottom = clamp(in.y + in.height + margin, 0, height);
	*out = (struct box){left, top, right - left, bottom - top};
	return out->width > 0 && out->height > 0;
}

static void rounded(cairo_t *cr, const struct frost_card *c, double dy) {
	double left = c->x;
	double top = c->y + dy;
	double right = left + c->width;
	double bottom = top + c->height;
	double r = c->radius;
	cairo_new_sub_path(cr);
	cairo_arc(cr, right - r, top + r, r, -M_PI / 2, 0);
	cairo_arc(cr, right - r, bottom - r, r, 0, M_PI / 2);
	cairo_arc(cr, left + r, bottom - r, r, M_PI / 2, M_PI);
	cairo_arc(cr, left + r, top + r, r, M_PI, 1.5 * M_PI);
	cairo_close_path(cr);
}

static void disc(cairo_t *cr, const struct frost_card *c, double dy) {
	cairo_new_sub_path(cr);
	cairo_arc(cr, c->avatar_x, c->avatar_y + dy, c->avatar_radius, 0,
		2 * M_PI);
}

struct softened {
	const struct frost_card *card;
	cairo_surface_t *source;
	// the shadow's shape when source is NULL
	bool avatar;
	double dy;
	// in the shape, so the upscale's dither covers it
	double alpha;
};

// in background pixels, over the canvas
static void paint(cairo_t *cr, const struct softened *what) {
	if (what->source) {
		cairo_set_source_surface(cr, what->source, 0, 0);
		cairo_pattern_set_filter(
			cairo_get_source(cr), CAIRO_FILTER_GOOD);
		cairo_paint(cr);
		return;
	}
	if (what->avatar) {
		disc(cr, what->card, what->dy);
	} else {
		rounded(cr, what->card, what->dy);
	}
	cairo_set_source_rgba(cr, 0, 0, 0, what->alpha);
	cairo_fill(cr);
}

// what lies in the box, blurred at a reduced size and scaled back up
static cairo_surface_t *soften(const struct softened *what,
	cairo_format_t format, struct box at, double sigma) {
	int32_t factor = blur_factor(sigma);
	cairo_surface_t *canvas = cairo_image_surface_create(format,
		(at.width + factor - 1) / factor,
		(at.height + factor - 1) / factor);
	cairo_surface_t *out =
		cairo_image_surface_create(format, at.width, at.height);
	cairo_t *cr = cairo_create(canvas);
	cairo_scale(cr, 1.0 / factor, 1.0 / factor);
	cairo_translate(cr, -at.x, -at.y);
	paint(cr, what);
	bool ok = cairo_status(cr) == CAIRO_STATUS_SUCCESS &&
		  cairo_surface_status(out) == CAIRO_STATUS_SUCCESS;
	cairo_destroy(cr);
	ok = ok && blur_scale(canvas, sigma / factor, factor, out);
	cairo_surface_destroy(canvas);
	if (!ok) {
		cairo_surface_destroy(out);
		return NULL;
	}
	return out;
}

static bool cast(cairo_surface_t *onto, int32_t ox, int32_t oy,
	const struct frost_card *c, bool avatar, bool cut) {
	const struct frost_shadow *s =
		avatar ? &c->avatar_shadow : &c->card_shadow;
	if (s->sigma <= 0 || s->alpha <= 0) {
		return true;
	}
	struct box shape = {c->x, c->y, c->width, c->height};
	if (avatar) {
		int32_t r = (int32_t)ceil(c->avatar_radius);
		shape = (struct box){(int32_t)c->avatar_x - r,
			(int32_t)c->avatar_y - r, 2 * r, 2 * r};
	}
	shape.x -= ox;
	shape.y += (int32_t)lround(s->offset) - oy;
	struct box at;
	if (!grow(shape, reach(s->sigma), cairo_image_surface_get_width(onto),
		    cairo_image_surface_get_height(onto), &at)) {
		return true;
	}
	int32_t factor = blur_factor(s->sigma);
	cairo_surface_t *mask = cairo_image_surface_create(CAIRO_FORMAT_ARGB32,
		(at.width + factor - 1) / factor,
		(at.height + factor - 1) / factor);
	cairo_surface_t *under = cairo_image_surface_create(
		CAIRO_FORMAT_RGB24, at.width, at.height);
	cairo_t *cr = cairo_create(mask);
	cairo_scale(cr, 1.0 / factor, 1.0 / factor);
	cairo_translate(cr, -at.x - ox, -at.y - oy);
	struct softened what = {.card = c,
		.avatar = avatar,
		.dy = s->offset,
		.alpha = s->alpha};
	paint(cr, &what);
	cairo_destroy(cr);
	cr = cairo_create(under);
	cairo_set_source_surface(cr, onto, -at.x, -at.y);
	cairo_paint(cr);
	cairo_destroy(cr);
	bool ok = cairo_surface_status(mask) == CAIRO_STATUS_SUCCESS &&
		  cairo_surface_status(under) == CAIRO_STATUS_SUCCESS &&
		  blur_shade(mask, s->sigma / factor, factor, under);
	cr = cairo_create(onto);
	if (ok && cut) {
		cairo_rectangle(cr, at.x, at.y, at.width, at.height);
		cairo_translate(cr, -ox, -oy);
		rounded(cr, c, 0);
		cairo_identity_matrix(cr);
		cairo_set_fill_rule(cr, CAIRO_FILL_RULE_EVEN_ODD);
		cairo_clip(cr);
	}
	if (ok) {
		cairo_set_source_surface(cr, under, at.x, at.y);
		cairo_paint(cr);
		ok = cairo_status(cr) == CAIRO_STATUS_SUCCESS;
	}
	cairo_destroy(cr);
	cairo_surface_destroy(mask);
	cairo_surface_destroy(under);
	return ok;
}

static bool shadow_equal(
	const struct frost_shadow *a, const struct frost_shadow *b) {
	return a->offset == b->offset && a->sigma == b->sigma &&
	       a->alpha == b->alpha;
}

// every field comes from the same arithmetic, so exact equality is right
bool frost_card_equal(const struct frost_card *a, const struct frost_card *b) {
	return a->x == b->x && a->y == b->y && a->width == b->width &&
	       a->height == b->height && a->radius == b->radius &&
	       a->avatar_x == b->avatar_x && a->avatar_y == b->avatar_y &&
	       a->avatar_radius == b->avatar_radius && a->sigma == b->sigma &&
	       shadow_equal(&a->card_shadow, &b->card_shadow) &&
	       shadow_equal(&a->avatar_shadow, &b->avatar_shadow);
}

bool frost_apply(cairo_surface_t *target, const struct frost_card *card,
	struct frost *frost) {
	*frost = (struct frost){.card = *card};
	int32_t width = cairo_image_surface_get_width(target);
	int32_t height = cairo_image_surface_get_height(target);
	struct box body = {card->x, card->y, card->width, card->height};
	struct box at;
	cairo_surface_flush(target);
	if (grow(body, reach(card->sigma), width, height, &at)) {
		struct softened what = {.card = card, .source = target};
		frost->image =
			soften(&what, CAIRO_FORMAT_RGB24, at, card->sigma);
		frost->x = at.x;
		frost->y = at.y;
	}
	// the avatar's shadow falls on the card's glass too
	bool ok = frost->image &&
		  cast(frost->image, frost->x, frost->y, card, true, false) &&
		  cast(target, 0, 0, card, false, true) &&
		  cast(target, 0, 0, card, true, true);
	if (!ok) {
		frost_finish(frost);
	}
	return ok;
}

void frost_finish(struct frost *frost) {
	cairo_surface_destroy(frost->image);
	frost->image = NULL;
}
