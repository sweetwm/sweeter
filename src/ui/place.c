#include "config/config.h"
#include "ui/internal.h"
#include "ui/ui.h"
#include "wayland/scale.h"

bool ui_shows(const struct ui_content *content, enum ui_part part) {
	const struct config *config = content->config;
	if (part == UI_CLOCK) {
		return config->clock.enabled || config->date.enabled;
	}
	return true;
}

int32_t ui_clock_height(const struct config *config) {
	int32_t height = config->clock.enabled ? ui_theme.time_line : 0;
	if (config->date.enabled) {
		height += (height > 0 ? ui_theme.date_gap : 0) +
			  ui_theme.date_line;
	}
	return height;
}

static int32_t snap(int32_t value, int32_t step) {
	return value < 0 ? 0 : (value + step / 2) / step * step;
}

static int32_t round_up(int32_t value, int32_t step) {
	return (value + step - 1) / step * step;
}

// at most want and the room, and never zero
static int32_t fit(int32_t want, int32_t room, int32_t step) {
	int32_t width = (want < room ? want : room) / step * step;
	return width > 0 ? width : step;
}

struct column {
	bool clock;
	int32_t clock_height;
	int32_t gap;
	int32_t card_height;
	int32_t top;
};

// the clock and card as one column, 3/10 of the spare height above it as
// in the mockup; a short window loses the gap first, then the clock
static struct column stack(
	const struct ui_content *content, int32_t height, int32_t step) {
	struct column c = {
		.clock = ui_shows(content, UI_CLOCK),
		.clock_height =
			round_up(ui_clock_height(content->config), step),
		.gap = snap(ui_theme.clock_card_gap, step),
		.card_height = round_up(
			ui_theme.card_overhang + ui_theme.card_height, step),
	};
	int32_t spare = height - c.card_height;
	if (c.clock) {
		spare -= c.clock_height + c.gap;
		if (spare < 0) {
			int32_t cut =
				round_up(-spare < c.gap ? -spare : c.gap, step);
			c.gap -= cut;
			spare += cut;
		}
		if (spare < 0) {
			c.clock = false;
			spare = height - c.card_height;
		}
	}
	c.top = snap(spare * ui_theme.top_share / 10, step);
	return c;
}

bool ui_place(const struct ui_content *content, enum ui_part part,
	int32_t width, int32_t height, uint32_t scale, struct ui_rect *rect) {
	if (width <= 0 || height <= 0 || width > SCALE_SIDE_MAX ||
		height > SCALE_SIDE_MAX) {
		return false;
	}
	int32_t step = scale_step(scale);
	struct column c = stack(content, height, step);
	if (part == UI_CLOCK && !c.clock) {
		return false;
	}
	int32_t want =
		part == UI_CLOCK ? ui_theme.clock_width : ui_theme.card_width;
	int32_t w = fit(want, width, step);
	*rect = (struct ui_rect){
		.x = snap((width - w) / 2, step),
		.y = part == UI_CLOCK || !c.clock
			     ? c.top
			     : c.top + c.clock_height + c.gap,
		.width = w,
		.height = part == UI_CLOCK ? c.clock_height : c.card_height,
	};
	return true;
}

// the mockup's row: lock, text, eye, submit button
struct ui_field ui_field_place(int32_t width, bool eye) {
	const struct ui_theme *t = &ui_theme;
	int32_t inner = width - 2 * t->card_padding;
	int32_t box_width = inner > t->submit_size ? inner : width;
	struct ui_field f = {
		.box = {.x = (width - box_width) / 2,
			.y = t->field_top,
			.width = box_width,
			.height = t->field_height},
		.centre_y = t->field_top + t->field_height / 2.0,
	};
	double right = f.box.x + f.box.width - t->field_pad_right;
	f.submit_x = right - t->submit_size / 2.0;
	f.text_right = right - t->submit_size - t->field_gap;
	if (eye) {
		double eye_right = f.text_right - t->eye_margin;
		f.eye_x = eye_right - t->icon_size / 2.0;
		f.text_right = eye_right - t->icon_size - t->field_gap;
	}
	f.text_left = f.box.x + t->field_pad_left + t->icon_size +
		      t->field_gap + t->text_inset;
	return f;
}
