#include <string.h>

#include "ui/ui.h"
#include "wayland/scale.h"

static int64_t size_of(const struct ui_rect *r) {
	return (int64_t)r->width * r->height;
}

// the configured output, then the largest, then the leftmost and topmost
static bool better(const struct ui_output *a, const struct ui_output *b,
	const char *main) {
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

size_t ui_area(const struct ui_output *outputs, size_t count, const char *main,
	int32_t width, int32_t height, uint32_t scale, struct ui_rect *area) {
	*area = (struct ui_rect){0, 0, width, height};
	if (count < 2) {
		return count;
	}
	int64_t left = INT32_MAX;
	int64_t top = INT32_MAX;
	int64_t right = INT32_MIN;
	int64_t bottom = INT32_MIN;
	size_t best = 0;
	for (size_t i = 0; i < count; i++) {
		const struct ui_rect *r = &outputs[i].rect;
		if (r->width <= 0 || r->height <= 0) {
			return count;
		}
		left = r->x < left ? r->x : left;
		top = r->y < top ? r->y : top;
		right = (int64_t)r->x + r->width > right
				? (int64_t)r->x + r->width
				: right;
		bottom = (int64_t)r->y + r->height > bottom
				 ? (int64_t)r->y + r->height
				 : bottom;
		if (better(&outputs[i], &outputs[best], main)) {
			best = i;
		}
	}
	// only a window over exactly these outputs maps them onto its pixels
	if (right - left != width || bottom - top != height) {
		return count;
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
