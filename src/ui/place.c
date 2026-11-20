#include "accounts/users.h"
#include "background/frost.h"
#include "config/config.h"
#include "input/input.h"
#include "sessions/sessions.h"
#include "ui/internal.h"
#include "ui/ui.h"
#include "wayland/scale.h"

bool ui_shows(const struct ui_content *content, enum ui_part part) {
	const struct config *config = content->config;
	if (part == UI_CLOCK) {
		return config->clock.enabled || config->date.enabled;
	}
	if (part == UI_MENU) {
		return content->sessions->count > 0;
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

size_t ui_menu_rows(
	const struct ui_content *content, int32_t height, size_t *first) {
	const struct ui_theme *t = &ui_theme;
	int32_t room = (height - 2 * t->menu_pad - t->menu_head) / t->menu_item;
	size_t count = content->sessions->count;
	size_t rows = room < 0 ? 0 : (size_t)room;
	rows = rows < count ? rows : count;
	size_t highlight = content->input->highlight;
	*first = rows > 0 && highlight >= rows ? highlight - rows + 1 : 0;
	return rows;
}

// beside the card at the selector, as in the mockup, when that fits;
// otherwise over the card under the selector, raised to fit
static bool place_menu(const struct ui_content *content,
	const struct ui_rect *card, int32_t width, int32_t height, int32_t step,
	struct ui_rect *rect) {
	const struct ui_theme *t = &ui_theme;
	int32_t want = 2 * t->menu_pad + t->menu_head +
		       (int32_t)content->sessions->count * t->menu_item;
	*rect = (struct ui_rect){
		.x = card->x + card->width,
		.y = snap(card->y + t->session_top - t->menu_raise, step),
		.width = round_up(t->menu_gap + t->menu_width, step),
		.height = round_up(want, step),
	};
	if (rect->x + rect->width <= width &&
		rect->y + rect->height <= height) {
		return true;
	}
	// never as wide as the side placement, which has the connector
	rect->width = fit(t->menu_width, width, step);
	rect->x = snap(card->x + (card->width - rect->width) / 2, step);
	if (rect->x + rect->width > width) {
		rect->x = (width - rect->width) / step * step;
	}
	rect->y = round_up(
		card->y + t->session_top + t->session_height + t->menu_pad,
		step);
	if (rect->height > height) {
		rect->height = height / step * step;
	}
	if (rect->y + rect->height > height) {
		rect->y = (height - rect->height) / step * step;
	}
	size_t first = 0;
	return ui_menu_rows(content, rect->height, &first) > 0;
}

int32_t ui_users_width(size_t count) {
	const struct ui_theme *t = &ui_theme;
	int32_t items = (int32_t)count + 1;
	return t->users_pad + items * t->users_item +
	       (items - 1) * t->users_gap + t->users_label_gap +
	       t->users_label_room + t->users_pad_right;
}

// the bottom left corner as in the mockup, unless the card is there
static bool place_users(const struct ui_content *content,
	const struct ui_rect *card, int32_t width, int32_t height, int32_t step,
	struct ui_rect *rect) {
	const struct ui_theme *t = &ui_theme;
	*rect = (struct ui_rect){
		.x = snap(t->users_left, step),
		.width = round_up(ui_users_width(content->users->count), step),
		.height = round_up(t->users_height, step),
	};
	int32_t top = height - t->users_bottom - rect->height;
	rect->y = top / step * step;
	bool clear = rect->x + rect->width <= card->x ||
		     rect->y >= card->y + card->height;
	return top >= 0 && rect->x + rect->width <= width && clear;
}

bool ui_place(const struct ui_content *content, enum ui_part part,
	int32_t width, int32_t height, uint32_t scale, struct ui_rect *rect) {
	if (width <= 0 || height <= 0 || width > SCALE_SIDE_MAX ||
		height > SCALE_SIDE_MAX) {
		return false;
	}
	int32_t step = scale_step(scale);
	struct column c = stack(content, height, step);
	if ((part == UI_CLOCK && !c.clock) ||
		(part == UI_MENU && !content->input->menu_open)) {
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
	struct ui_rect card = *rect;
	if (part == UI_MENU) {
		return place_menu(content, &card, width, height, step, rect);
	}
	if (part == UI_USERS) {
		return place_users(content, &card, width, height, step, rect);
	}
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

// the same arithmetic as the card's own drawing, so the two line up to the
// pixel: the part's corner is whole, and each offset is rounded on its own
void ui_frost_card(
	const struct ui_rect *rect, uint32_t scale, struct frost_card *card) {
	const struct ui_theme *t = &ui_theme;
	double s = scale_factor(scale);
	int32_t left = scale_physical(scale, rect->x);
	int32_t top = scale_physical(scale, rect->y);
	int32_t width = scale_physical(scale, rect->width);
	int32_t overhang = scale_physical(scale, t->card_overhang);
	double avatar = scale_physical(scale, t->avatar_size) / 2.0;
	*card = (struct frost_card){
		.x = left,
		.y = top + overhang,
		.width = width,
		.height = scale_physical(
				  scale, t->card_overhang + t->card_height) -
			  overhang,
		.radius = t->card_radius * s,
		.avatar_x = left + width / 2.0,
		.avatar_y = top + avatar,
		.avatar_radius = avatar,
		.sigma = t->frost_sigma * s,
		.card_shadow = {t->card_shadow_y * s, t->card_shadow_sigma * s,
			t->shadow_alpha},
		.avatar_shadow = {t->avatar_shadow_y * s,
			t->avatar_shadow_sigma * s, t->shadow_alpha},
	};
}
