#include "accounts/users.h"
#include "background/frost.h"
#include "config/config.h"
#include "input/input.h"
#include "net/wifi.h"
#include "power/battery.h"
#include "power/power.h"
#include "sessions/sessions.h"
#include "ui/internal.h"
#include "ui/ui.h"
#include "wayland/scale.h"

bool ui_shows(const struct ui_content *content, enum ui_part part) {
	const struct config *config = content->config;
	switch (part) {
	case UI_CLOCK:
		return config->clock.enabled || config->date.enabled;
	case UI_MENU:
		return content->sessions->count > 0;
	case UI_POWER:
		return content->power->count > 0;
	case UI_HOST:
		return content->hostname[0] != '\0';
	case UI_STATUS:
		return config->status.battery || config->status.wifi;
	case UI_USERS:
		return config->accounts.list;
	case UI_CARD:
	case UI_LAYOUT:
	case UI_PARTS:
		break;
	}
	return true;
}

// the clock part's height for the lines the config shows
static int32_t clock_height(const struct config *config) {
	int32_t height = config->clock.enabled ? ui_theme.time_line : 0;
	if (config->date.enabled) {
		height += (height > 0 ? ui_theme.date_gap : 0) +
			  ui_theme.date_line;
	}
	return height;
}

static bool apart(const struct ui_rect *a, const struct ui_rect *b) {
	return a->x + a->width <= b->x || b->x + b->width <= a->x ||
	       a->y + a->height <= b->y || b->y + b->height <= a->y;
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
		.clock_height = round_up(clock_height(content->config), step),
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
	if (rect->x + rect->width <= width) {
		if (rect->y + rect->height <= height) {
			return true;
		}
		// too tall to hang from the selector: raised to end with the
		// card, clear of the power buttons
		int32_t top = card->y + card->height - rect->height;
		if (top >= 0) {
			rect->y = top;
			return true;
		}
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

int32_t ui_menu_lift(const struct ui_content *content, int32_t width,
	int32_t height, int32_t step) {
	struct ui_rect card;
	struct ui_rect menu;
	if (!ui_place(content, UI_CARD, width, height, step, &card) ||
		!ui_place(content, UI_MENU, width, height, step, &menu)) {
		return 0;
	}
	const struct ui_theme *t = &ui_theme;
	return snap(card.y + t->session_top - t->menu_raise, step) - menu.y;
}

static int32_t users_width(size_t count) {
	const struct ui_theme *t = &ui_theme;
	int32_t items = (int32_t)count + 1;
	return t->users_pad + items * t->users_item +
	       (items - 1) * t->users_gap + t->users_label_gap +
	       t->users_label_room + t->users_pad_right;
}

int32_t ui_power_buttons(size_t count) {
	const struct ui_theme *t = &ui_theme;
	int32_t n = (int32_t)count;
	return n * t->power_item + (n > 0 ? n - 1 : 0) * t->power_gap;
}

// the tooltip may be wider than the buttons
static int32_t power_width(size_t count) {
	const struct ui_theme *t = &ui_theme;
	int32_t buttons = ui_power_buttons(count) + 2 * t->power_margin;
	return buttons > t->tip_room ? buttons : t->tip_room;
}

// the label's room included
static int32_t pill_width(void) {
	const struct ui_theme *t = &ui_theme;
	return 2 * t->pill_pad + t->pill_icon + t->pill_gap + t->pill_room;
}

bool ui_shows_wifi(const struct ui_content *content) {
	return content->config->status.wifi && content->wifi->count > 0;
}

bool ui_shows_battery(const struct ui_content *content) {
	return content->config->status.battery && content->battery->count > 0;
}

// the Wi-Fi icon, then the battery's icon and level
int32_t ui_status_width(const struct ui_content *content) {
	const struct ui_theme *t = &ui_theme;
	bool wifi = ui_shows_wifi(content);
	bool battery = ui_shows_battery(content);
	if (!wifi && !battery) {
		return 0;
	}
	int32_t width = 2 * t->pill_pad;
	if (wifi) {
		width += t->pill_icon + (battery ? t->status_gap : 0);
	}
	if (battery) {
		width += t->pill_icon + t->status_gap + t->status_room;
	}
	return width;
}

// the bottom right corner as in the mockup, the glow's margin outside it,
// unless the card is there
static bool place_power(const struct ui_content *content,
	const struct ui_rect *card, int32_t width, int32_t height, int32_t step,
	struct ui_rect *rect) {
	const struct ui_theme *t = &ui_theme;
	*rect = (struct ui_rect){
		.width = round_up(power_width(content->power->count), step),
		.height = round_up(t->tip_height + t->tip_gap + t->power_item +
					   t->power_margin,
			step),
	};
	int32_t left = width - t->power_right + t->power_margin - rect->width;
	int32_t top = height - t->power_bottom + t->power_margin - rect->height;
	rect->x = left / step * step;
	rect->y = top / step * step;
	return left >= 0 && top >= 0 && rect->x + rect->width <= width &&
	       rect->y + rect->height <= height && apart(rect, card);
}

// the bottom left corner as in the mockup, unless the card or the power
// buttons are there
static bool place_users(const struct ui_content *content,
	const struct ui_rect *card, int32_t width, int32_t height, int32_t step,
	struct ui_rect *rect) {
	const struct ui_theme *t = &ui_theme;
	*rect = (struct ui_rect){
		.x = snap(t->users_left, step),
		.width = round_up(users_width(content->users->count), step),
		.height = round_up(t->users_height, step),
	};
	int32_t top = height - t->users_bottom - rect->height;
	rect->y = top / step * step;
	struct ui_rect power;
	bool clear =
		apart(rect, card) && !(ui_shows(content, UI_POWER) &&
					     place_power(content, card, width,
						     height, step, &power) &&
					     !apart(rect, &power));
	return top >= 0 && rect->x + rect->width <= width && clear;
}

// what the top corners keep clear of
struct top {
	const struct ui_rect *clock;
	bool shows_clock;
	const struct ui_rect *card;
	int32_t width;
	int32_t step;
	int32_t status_width;
};

// against its outer edge: the hostname's left, the others' right
static bool pill_fits(const struct top *top, enum ui_part part, int32_t edge,
	struct ui_rect *rect) {
	const struct ui_theme *t = &ui_theme;
	int32_t step = top->step;
	int32_t want = part == UI_STATUS ? top->status_width : pill_width();
	*rect = (struct ui_rect){
		.y = snap(t->pill_top, step),
		.width = round_up(want, step),
		.height = round_up(t->pill_height, step),
	};
	int32_t left = part == UI_HOST ? edge : edge - rect->width;
	rect->x = part == UI_HOST ? snap(left, step) : left / step * step;
	return left >= 0 && rect->x + rect->width <= top->width &&
	       apart(rect, top->card) &&
	       (!top->shows_clock || apart(rect, top->clock));
}

static bool place_pill(const struct ui_content *content, enum ui_part part,
	const struct top *top, struct ui_rect *rect) {
	const struct ui_theme *t = &ui_theme;
	struct ui_rect host;
	bool shows_host = ui_shows(content, UI_HOST) &&
			  pill_fits(top, UI_HOST, t->pill_side, &host);
	if (part == UI_HOST) {
		*rect = host;
		return shows_host;
	}
	struct ui_rect status;
	int32_t right = top->width - t->pill_side;
	bool shows_status = top->status_width > 0 &&
			    pill_fits(top, UI_STATUS, right, &status) &&
			    (!shows_host || apart(&status, &host));
	if (part == UI_STATUS) {
		*rect = status;
		return shows_status;
	}
	if (shows_status) {
		right = status.x - t->pills_gap;
	}
	return content->input->layouts >= 1 &&
	       pill_fits(top, UI_LAYOUT, right, rect) &&
	       (!shows_host || apart(rect, &host));
}

static struct ui_rect column_part(const struct column *c, enum ui_part part,
	int32_t width, int32_t step) {
	int32_t want =
		part == UI_CLOCK ? ui_theme.clock_width : ui_theme.card_width;
	int32_t w = fit(want, width, step);
	return (struct ui_rect){
		.x = snap((width - w) / 2, step),
		.y = part == UI_CLOCK || !c->clock
			     ? c->top
			     : c->top + c->clock_height + c->gap,
		.width = w,
		.height = part == UI_CLOCK ? c->clock_height : c->card_height,
	};
}

bool ui_place(const struct ui_content *content, enum ui_part part,
	int32_t width, int32_t height, int32_t step, struct ui_rect *rect) {
	if (width <= 0 || height <= 0 || width > SCALE_SIDE_MAX ||
		height > SCALE_SIDE_MAX || step <= 0) {
		return false;
	}
	struct column c = stack(content, height, step);
	struct ui_rect clock = column_part(&c, UI_CLOCK, width, step);
	struct ui_rect card = column_part(&c, UI_CARD, width, step);
	switch (part) {
	case UI_CLOCK:
		*rect = clock;
		return c.clock;
	case UI_CARD:
		*rect = card;
		return true;
	case UI_MENU:
		return content->input->menu_open &&
		       place_menu(content, &card, width, height, step, rect);
	case UI_USERS:
		return place_users(content, &card, width, height, step, rect);
	case UI_POWER:
		return place_power(content, &card, width, height, step, rect);
	case UI_HOST:
	case UI_LAYOUT:
	case UI_STATUS: {
		struct top top = {&clock, c.clock, &card, width, step,
			ui_status_width(content)};
		return place_pill(content, part, &top, rect);
	}
	case UI_PARTS:
		break;
	}
	return false;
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
