#include <math.h>

#include "background/frost.h"
#include "config/config.h"
#include "log.h"
#include "render/text.h"
#include "ui/clock.h"
#include "ui/internal.h"
#include "ui/ui.h"
#include "wayland/scale.h"

void ui_set_source(cairo_t *cr, struct color color, double alpha) {
	cairo_set_source_rgba(cr, color.red / 255.0, color.green / 255.0,
		color.blue / 255.0, color.alpha / 255.0 * alpha);
}

// the time is centred as if every digit were the widest, so it never shifts
static void draw_clock(struct ui *ui, cairo_t *cr, int32_t width) {
	const struct config *config = ui->content->config;
	const struct clock *clock = ui->content->clock;
	double s = scale_factor(ui->scale);
	int32_t date_top = 0;
	if (config->clock.enabled) {
		if (!ui->digits.widest) {
			text_measure_digits(ui->time, &ui->digits);
		}
		text_set(ui->time, clock->time);
		ui_set_source(cr, config->theme.text, 1);
		text_draw_digits_centred(cr, ui->time, &ui->digits, width,
			ui_theme.time_line / 2.0 * s);
		date_top = ui_theme.time_line + ui_theme.date_gap;
	}
	if (config->date.enabled) {
		text_set(ui->date, clock->date);
		ui_set_source(cr, config->theme.muted, 1);
		text_draw_centred(cr, ui->date, width,
			(date_top + ui_theme.date_line / 2.0) * s);
	}
}

void ui_rounded(cairo_t *cr, double left, double top, double right,
	double bottom, double radius) {
	cairo_new_sub_path(cr);
	cairo_arc(cr, right - radius, top + radius, radius, -M_PI / 2, 0);
	cairo_arc(cr, right - radius, bottom - radius, radius, 0, M_PI / 2);
	cairo_arc(cr, left + radius, bottom - radius, radius, M_PI / 2, M_PI);
	cairo_arc(cr, left + radius, top + radius, radius, M_PI, 1.5 * M_PI);
	cairo_close_path(cr);
}

void ui_pill(cairo_t *cr, double left, double top, double right, double bottom,
	uint32_t scale, struct color fill, struct color border) {
	double radius = (bottom - top) / 2;
	ui_rounded(cr, left, top, right, bottom, radius);
	ui_set_source(cr, fill, 1);
	cairo_fill(cr);
	// whole pixels, inset by half, so the line stays sharp
	double line = fmax(1, round(scale_factor(scale)));
	double in = line / 2;
	ui_rounded(
		cr, left + in, top + in, right - in, bottom - in, radius - in);
	ui_set_source(cr, border, 1);
	cairo_set_line_width(cr, line);
	cairo_stroke(cr);
}

void ui_glow(cairo_t *cr, double left, double top, double right, double bottom,
	uint32_t scale, struct color color) {
	double glow = round(ui_theme.field_glow * scale_factor(scale));
	double radius = (bottom - top) / 2;
	ui_rounded(cr, left - glow / 2, top - glow / 2, right + glow / 2,
		bottom + glow / 2, radius + glow / 2);
	ui_set_source(cr, color, 0.12);
	cairo_set_line_width(cr, glow);
	cairo_stroke(cr);
}

// the background blurred under the glass, when it was made for this place
static void draw_frost(const struct ui *ui, cairo_t *cr,
	const struct ui_rect *rect, double top, double bottom) {
	const struct frost *frost = ui->content->frost;
	struct frost_card card;
	ui_frost_card(rect, ui->scale, &card);
	if (!frost || !frost_card_equal(&frost->card, &card)) {
		return;
	}
	cairo_save(cr);
	ui_rounded(cr, 0, top, card.width, bottom, card.radius);
	cairo_clip(cr);
	cairo_set_source_surface(cr, frost->image, frost->x - card.x,
		frost->y - scale_physical(ui->scale, rect->y));
	cairo_paint(cr);
	cairo_restore(cr);
}

// the panel below the avatar's overhang over its frost, its border inside
// the edge
static void draw_card(
	struct ui *ui, cairo_t *cr, const struct ui_rect *rect, int32_t width) {
	const struct config *config = ui->content->config;
	uint32_t scale = ui->scale;
	double s = scale_factor(scale);
	double top = scale_physical(scale, ui_theme.card_overhang);
	double bottom = scale_physical(
		scale, ui_theme.card_overhang + ui_theme.card_height);
	double radius = ui_theme.card_radius * s;
	draw_frost(ui, cr, rect, top, bottom);
	ui_rounded(cr, 0, top, width, bottom, radius);
	ui_set_source(cr, config->theme.panel, 1);
	cairo_fill(cr);
	// whole pixels, inset by half, so the line stays sharp
	double line = fmax(1, round(ui_theme.card_border * s));
	double in = line / 2;
	ui_rounded(cr, in, top + in, width - in, bottom - in, radius - in);
	ui_set_source(cr, config->theme.border, 1);
	cairo_set_line_width(cr, line);
	cairo_stroke(cr);
}

bool ui_draw(struct ui *ui, enum ui_part part, cairo_t *cr,
	const struct ui_rect *rect) {
	int32_t width = scale_physical(ui->scale, rect->width);
	if (part == UI_CLOCK) {
		draw_clock(ui, cr, width);
	} else if (part == UI_MENU) {
		ui_draw_menu(ui, cr, rect);
	} else if (part == UI_USERS) {
		ui_draw_users(ui, cr, rect);
	} else if (part == UI_POWER) {
		ui_draw_power(ui, cr, rect);
	} else if (part == UI_HOST || part == UI_LAYOUT) {
		ui_draw_pill(ui, part, cr, rect);
	} else if (part == UI_STATUS) {
		ui_draw_status_pill(ui, cr);
	} else {
		draw_card(ui, cr, rect, width);
		if (!ui_draw_card(ui, cr, rect)) {
			return false;
		}
	}
	cairo_status_t status = cairo_status(cr);
	if (status != CAIRO_STATUS_SUCCESS) {
		log_error("failed to draw the UI: %s",
			cairo_status_to_string(status));
		return false;
	}
	return true;
}

struct ui_cursor ui_cursor(void) {
	return (struct ui_cursor){ui_theme.cursor_size, ui_theme.cursor_tip};
}

// a plain arrow, light with a dark edge so it reads on any background
void ui_draw_cursor(cairo_t *cr, const struct config *config, uint32_t scale) {
	static const double arrow[][2] = {{0, 0}, {0, 16}, {4, 12.5},
		{6.6, 18.6}, {9.3, 17.5}, {6.8, 11.5}, {12, 11.5}};
	double s = scale_factor(scale);
	cairo_save(cr);
	cairo_scale(cr, s, s);
	cairo_translate(cr, ui_theme.cursor_tip, ui_theme.cursor_tip);
	cairo_new_path(cr);
	for (size_t i = 0; i < sizeof arrow / sizeof arrow[0]; i++) {
		cairo_line_to(cr, arrow[i][0], arrow[i][1]);
	}
	cairo_close_path(cr);
	ui_set_source(cr, config->theme.text, 1);
	cairo_fill_preserve(cr);
	ui_set_source(cr, config->background.color, 1);
	cairo_set_line_width(cr, ui_theme.cursor_line);
	cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
	cairo_stroke(cr);
	cairo_restore(cr);
}
