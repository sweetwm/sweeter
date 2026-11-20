#include <math.h>

#include "accounts/users.h"
#include "config/config.h"
#include "input/input.h"
#include "render/icon.h"
#include "render/text.h"
#include "ui/internal.h"
#include "ui/ui.h"
#include "wayland/scale.h"

static const char label[] = "Other user";

// a disc's left edge on the part; the one after the last is the label's
static int32_t item_left(size_t index) {
	const struct ui_theme *t = &ui_theme;
	return t->users_pad + (int32_t)index * (t->users_item + t->users_gap);
}

static void draw_disc(
	struct ui *ui, cairo_t *cr, size_t index, bool shown, bool focused) {
	const struct ui_content *content = ui->content;
	const struct config *config = content->config;
	const struct ui_theme *t = &ui_theme;
	const struct users *users = content->users;
	uint32_t scale = ui->scale;
	double s = scale_factor(scale);
	double left = scale_physical(scale, item_left(index));
	double top =
		scale_physical(scale, (t->users_height - t->users_item) / 2);
	double size = scale_physical(scale, t->users_item);
	double x = left + size / 2;
	double y = top + size / 2;
	if (focused) {
		ui_glow(cr, left, top, left + size, top + size, scale,
			config->theme.accent);
	}
	size_t tints = sizeof t->user_tints / sizeof t->user_tints[0];
	bool other = index == users->count;
	const struct color *tint = t->user_tints[index % tints];
	cairo_new_sub_path(cr);
	cairo_arc(cr, x, y, size / 2, 0, 2 * M_PI);
	// the mockup's white at 6 %, from the border's 8 %
	ui_set_source(
		cr, other ? config->theme.border : tint[0], other ? 0.75 : 1);
	cairo_fill(cr);
	// the focused ring is fainter, as the field's is
	if (shown || focused) {
		double line = fmax(1, round(t->users_ring * s));
		cairo_new_sub_path(cr);
		cairo_arc(cr, x, y, size / 2 - line / 2, 0, 2 * M_PI);
		ui_set_source(cr, config->theme.accent, shown ? 1 : 0.55);
		cairo_set_line_width(cr, line);
		cairo_stroke(cr);
	}
	if (other) {
		ui_set_source(cr, config->theme.muted, 1);
		icon_plus(cr, x, y, t->icon_size * s);
		return;
	}
	char letter[5];
	text_set(ui->user_initial, ui_initial(users->list[index].name, letter));
	ui_set_source(cr, tint[1], 1);
	text_draw_centred(cr, ui->user_initial, 2 * x, y);
}

// a pill around the discs and the label, as wide as the label needs
void ui_draw_users(struct ui *ui, cairo_t *cr, const struct ui_rect *rect) {
	const struct ui_content *content = ui->content;
	const struct config *config = content->config;
	const struct input *input = content->input;
	const struct ui_theme *t = &ui_theme;
	size_t count = content->users->count;
	uint32_t scale = ui->scale;
	double s = scale_factor(scale);
	text_set(ui->user_label, label);
	PangoRectangle logical;
	pango_layout_get_extents(ui->user_label, NULL, &logical);
	double text = logical.width / (double)PANGO_SCALE;
	double label_left =
		(item_left(count + 1) - t->users_gap + t->users_label_gap) * s;
	double right = fmin(scale_physical(scale, rect->width),
		round(label_left + text + t->users_pad_right * s));
	double bottom = scale_physical(scale, t->users_height);
	ui_rounded(cr, 0, 0, right, bottom, bottom / 2);
	ui_set_source(cr, config->theme.panel, 1);
	cairo_fill(cr);
	// whole pixels, inset by half, so the line stays sharp
	double line = fmax(1, round(s));
	double in = line / 2;
	ui_rounded(cr, in, in, right - in, bottom - in, bottom / 2 - in);
	ui_set_source(cr, config->theme.border, 1);
	cairo_set_line_width(cr, line);
	cairo_stroke(cr);

	size_t shown = input_user_shown(input);
	bool focused = input->focus == INPUT_FOCUS_USERS;
	for (size_t i = 0; i <= count; i++) {
		draw_disc(ui, cr, i, i == shown,
			focused && i == input->user_highlight);
	}
	ui_set_source(cr, config->theme.muted, 1);
	text_draw(cr, ui->user_label, label_left, bottom / 2);
}

// the label belongs to Other user
enum ui_hit ui_hit_users(const struct ui_content *content,
	const struct ui_rect *rect, double x, double y, size_t *item) {
	const struct ui_theme *t = &ui_theme;
	size_t count = content->users->count;
	if (x < 0 || x >= rect->width || y < 0 || y >= t->users_height) {
		return UI_HIT_NONE;
	}
	for (size_t i = 0; i <= count; i++) {
		int32_t left = item_left(i);
		if (x >= left && x < left + t->users_item) {
			*item = i;
			return UI_HIT_USER;
		}
	}
	if (x >= item_left(count + 1) - t->users_gap) {
		*item = count;
		return UI_HIT_USER;
	}
	return UI_HIT_NONE;
}
