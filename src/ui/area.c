#include <stdlib.h>
#include <string.h>

#include "ui/internal.h"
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

static int64_t nearest(int64_t value, int64_t step) {
	return (value + step / 2) / step * step;
}

// the nearest third or quarter, which keeps the grid fine; percent 0 sizes
// the UI as 1080p on the area
static int64_t zoom_wanted(const struct ui_rect *area, uint32_t percent) {
	const struct ui_theme *t = &ui_theme;
	int64_t raw = (int64_t)percent * SCALE_DENOMINATOR / 100;
	if (percent == 0) {
		int64_t wide = ((int64_t)area->width * SCALE_DENOMINATOR +
				       t->zoom_width / 2) /
			       t->zoom_width;
		int64_t tall = ((int64_t)area->height * SCALE_DENOMINATOR +
				       t->zoom_height / 2) /
			       t->zoom_height;
		raw = wide < tall ? wide : tall;
	}
	int64_t thirds = nearest(raw, SCALE_DENOMINATOR / 3);
	int64_t quarters = nearest(raw, SCALE_DENOMINATOR / 4);
	return llabs(thirds - raw) < llabs(quarters - raw) ? thirds : quarters;
}

// a third or quarter whose draw scale is whole 120ths
static bool drawable(int64_t zoom, uint32_t scale) {
	return (zoom % (SCALE_DENOMINATOR / 3) == 0 ||
		       zoom % (SCALE_DENOMINATOR / 4) == 0) &&
	       zoom <= SCALE_MAX &&
	       zoom * scale <= (int64_t)SCALE_MAX * SCALE_DENOMINATOR &&
	       zoom * scale % SCALE_DENOMINATOR == 0;
}

static void view_at(const struct ui_rect *area, uint32_t scale, uint32_t zoom,
	struct ui_view *view) {
	uint32_t drawn = (uint32_t)((uint64_t)scale * zoom / SCALE_DENOMINATOR);
	// on both grids: whole logical pixels after zoom
	int32_t step = scale_step(drawn);
	while (step % scale_step(zoom) != 0) {
		step += scale_step(drawn);
	}
	int32_t unit = scale_physical(zoom, step);
	int32_t x = round_up(area->x, unit);
	int32_t y = round_up(area->y, unit);
	*view = (struct ui_view){
		.area = {x / unit * step, y / unit * step,
			(int32_t)((int64_t)(area->width - (x - area->x)) *
				  SCALE_DENOMINATOR / zoom),
			(int32_t)((int64_t)(area->height - (y - area->y)) *
				  SCALE_DENOMINATOR / zoom)},
		.zoom = zoom,
		.scale = drawn,
		.step = step,
	};
}

static bool card_fits(const struct ui_view *view) {
	const struct ui_theme *t = &ui_theme;
	return view->area.width >= round_up(t->card_width, view->step) &&
	       view->area.height >=
		       round_up(t->card_overhang + t->card_height, view->step);
}

// the controls besides the card; the clock and the pills may give way
static unsigned controls(
	const struct ui_content *content, const struct ui_view *view) {
	static const enum ui_part parts[] = {UI_USERS, UI_POWER};
	unsigned placed = 0;
	for (size_t i = 0; i < sizeof parts / sizeof parts[0]; i++) {
		struct ui_rect rect;
		if (ui_shows(content, parts[i]) &&
			ui_place(content, parts[i], view->area.width,
				view->area.height, view->step, &rect)) {
			placed |= 1U << i;
		}
	}
	return placed;
}

// the largest zoom up to the wanted one that draws on whole pixels, leaves
// the card whole and keeps the switcher and power buttons zoom 1 shows
void ui_zoom(const struct ui_content *content, const struct ui_rect *area,
	uint32_t scale, struct ui_view *view) {
	struct ui_view base;
	view_at(area, scale, SCALE_DENOMINATOR, &base);
	unsigned keep = controls(content, &base);
	uint32_t percent = (uint32_t)content->config->output.zoom;
	for (int64_t zoom = zoom_wanted(area, percent);
		zoom > SCALE_DENOMINATOR; zoom--) {
		if (!drawable(zoom, scale)) {
			continue;
		}
		view_at(area, scale, (uint32_t)zoom, view);
		if (card_fits(view) &&
			(controls(content, view) & keep) == keep) {
			return;
		}
	}
	*view = base;
}
