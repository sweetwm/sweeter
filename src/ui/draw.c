#include <math.h>

#include "config/config.h"
#include "log.h"
#include "render/text.h"
#include "ui/clock.h"
#include "ui/internal.h"
#include "ui/ui.h"
#include "wayland/scale.h"

static void set_source(cairo_t *cr, struct color color) {
	cairo_set_source_rgba(cr, color.red / 255.0, color.green / 255.0,
		color.blue / 255.0, color.alpha / 255.0);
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
		set_source(cr, config->theme.text);
		text_draw_digits_centred(cr, ui->time, &ui->digits, width,
			ui_theme.time_line / 2.0 * s);
		date_top = ui_theme.time_line + ui_theme.date_gap;
	}
	if (config->date.enabled) {
		text_set(ui->date, clock->date);
		set_source(cr, config->theme.muted);
		text_draw_centred(cr, ui->date, width,
			(date_top + ui_theme.date_line / 2.0) * s);
	}
}

static void rounded(cairo_t *cr, double left, double top, double right,
	double bottom, double radius) {
	cairo_new_sub_path(cr);
	cairo_arc(cr, right - radius, top + radius, radius, -M_PI / 2, 0);
	cairo_arc(cr, right - radius, bottom - radius, radius, 0, M_PI / 2);
	cairo_arc(cr, left + radius, bottom - radius, radius, M_PI / 2, M_PI);
	cairo_arc(cr, left + radius, top + radius, radius, M_PI, 1.5 * M_PI);
	cairo_close_path(cr);
}

// the panel below the avatar's overhang, its border inside the edge
static void draw_card(struct ui *ui, cairo_t *cr, int32_t width) {
	const struct config *config = ui->content->config;
	uint32_t scale = ui->scale;
	double s = scale_factor(scale);
	double top = scale_physical(scale, ui_theme.card_overhang);
	double bottom = scale_physical(
		scale, ui_theme.card_overhang + ui_theme.card_height);
	double radius = ui_theme.card_radius * s;
	rounded(cr, 0, top, width, bottom, radius);
	set_source(cr, config->theme.panel);
	cairo_fill(cr);
	// whole pixels, inset by half, so the line stays sharp
	double line = fmax(1, round(ui_theme.card_border * s));
	double in = line / 2;
	rounded(cr, in, top + in, width - in, bottom - in, radius - in);
	set_source(cr, config->theme.border);
	cairo_set_line_width(cr, line);
	cairo_stroke(cr);
}

bool ui_draw(struct ui *ui, enum ui_part part, cairo_t *cr,
	const struct ui_rect *rect) {
	int32_t width = scale_physical(ui->scale, rect->width);
	if (part == UI_CLOCK) {
		draw_clock(ui, cr, width);
	} else {
		draw_card(ui, cr, width);
	}
	cairo_status_t status = cairo_status(cr);
	if (status != CAIRO_STATUS_SUCCESS) {
		log_error("failed to draw the UI: %s",
			cairo_status_to_string(status));
		return false;
	}
	return true;
}
