#include <string.h>

#include "ui/ui.h"
#include "wayland/scale.h"

static int64_t size_of(const struct ui_rect *r) {
	return (int64_t)r->width * r->height;
}

// a laptop's own panel, dark while its lid is closed
static bool dark(const struct ui_output *output, bool lid_closed) {
	return lid_closed && (strncmp(output->name, "eDP-", 4) == 0 ||
				     strncmp(output->name, "LVDS-", 5) == 0);
}

static bool better(const struct ui_output *a, const struct ui_output *b,
	const char *main, bool lid_closed) {
	if (dark(a, lid_closed) != dark(b, lid_closed)) {
		return !dark(a, lid_closed);
	}
	bool a_main = main[0] && strcmp(a->name, main) == 0;
	bool b_main = main[0] && strcmp(b->name, main) == 0;
	if (a_main != b_main) {
		return a_main;
	}
	if (size_of(&a->rect) != size_of(&b->rect)) {
		return size_of(&a->rect) > size_of(&b->rect);
	}
	if (a->rect.x != b->rect.x) {
		return a->rect.x < b->rect.x;
	}
	return a->rect.y < b->rect.y;
}

static int32_t round_up(int32_t value, int32_t step) {
	return (value + step - 1) / step * step;
}

// the outputs' bounding box, which must be exactly the window
static bool spans(const struct ui_output *outputs, size_t count, int32_t width,
	int32_t height, int64_t *left, int64_t *top) {
	*left = INT32_MAX;
	*top = INT32_MAX;
	int64_t right = INT32_MIN;
	int64_t bottom = INT32_MIN;
	for (size_t i = 0; i < count; i++) {
		const struct ui_rect *r = &outputs[i].rect;
		if (r->width <= 0 || r->height <= 0) {
			return false;
		}
		*left = r->x < *left ? r->x : *left;
		*top = r->y < *top ? r->y : *top;
		right = (int64_t)r->x + r->width > right
				? (int64_t)r->x + r->width
				: right;
		bottom = (int64_t)r->y + r->height > bottom
				 ? (int64_t)r->y + r->height
				 : bottom;
	}
	// only a window over exactly these outputs maps them onto its pixels
	return count > 0 && right - *left == width && bottom - *top == height;
}

size_t ui_area(const struct ui_output *outputs, size_t count, const char *main,
	bool lid_closed, int32_t width, int32_t height, uint32_t scale,
	struct ui_rect *area) {
	*area = (struct ui_rect){0, 0, width, height};
	int64_t left = 0;
	int64_t top = 0;
	if (count < 2 || !spans(outputs, count, width, height, &left, &top)) {
		return count;
	}
	size_t best = 0;
	for (size_t i = 1; i < count; i++) {
		if (better(&outputs[i], &outputs[best], main, lid_closed)) {
			best = i;
		}
	}
	const struct ui_rect *r = &outputs[best].rect;
	int32_t step = scale_step(scale);
	int32_t x = (int32_t)(r->x - left);
	int32_t y = (int32_t)(r->y - top);
	// on the physical grid, so the parts on it stay sharp
	int32_t grid_x = round_up(x, step);
	int32_t grid_y = round_up(y, step);
	*area = (struct ui_rect){grid_x, grid_y, r->width - (grid_x - x),
		r->height - (grid_y - y)};
	return best;
}

static bool overlap(const struct ui_rect *a, const struct ui_rect *b) {
	return a->x < (int64_t)b->x + b->width &&
	       b->x < (int64_t)a->x + a->width &&
	       a->y < (int64_t)b->y + b->height &&
	       b->y < (int64_t)a->y + a->height;
}

// shared edges round alike, so neighbouring tiles meet without a gap
static bool split(const struct ui_output *outputs, size_t count, int32_t width,
	int32_t height, uint32_t scale, struct ui_rect *tiles) {
	int64_t left = 0;
	int64_t top = 0;
	if (count < 2 || !spans(outputs, count, width, height, &left, &top)) {
		return false;
	}
	for (size_t i = 0; i < count; i++) {
		const struct ui_rect *r = &outputs[i].rect;
		for (size_t j = i + 1; j < count; j++) {
			if (overlap(r, &outputs[j].rect)) {
				return false;
			}
		}
		int32_t x = (int32_t)(r->x - left);
		int32_t y = (int32_t)(r->y - top);
		int32_t px = scale_physical(scale, x);
		int32_t py = scale_physical(scale, y);
		tiles[i] = (struct ui_rect){px, py,
			scale_physical(scale, x + r->width) - px,
			scale_physical(scale, y + r->height) - py};
		if (tiles[i].width <= 0 || tiles[i].height <= 0) {
			return false;
		}
	}
	return true;
}

size_t ui_tiles(const struct ui_output *outputs, size_t count, int32_t width,
	int32_t height, uint32_t scale, struct ui_rect *tiles) {
	if (split(outputs, count, width, height, scale, tiles)) {
		return count;
	}
	tiles[0] = (struct ui_rect){0, 0, scale_physical(scale, width),
		scale_physical(scale, height)};
	return 1;
}
