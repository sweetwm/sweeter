#include <math.h>
#include <stdio.h>

#include "config/config.h"
#include "input/input.h"
#include "net/wifi.h"
#include "power/battery.h"
#include "render/icon.h"
#include "render/text.h"
#include "ui/internal.h"
#include "ui/ui.h"
#include "wayland/scale.h"

// as wide as its label, against the part's outer edge: the hostname's left,
// the layout's right
void ui_draw_pill(struct ui *ui, enum ui_part part, cairo_t *cr,
	const struct ui_rect *rect) {
	const struct ui_content *content = ui->content;
	const struct config *config = content->config;
	const struct ui_theme *t = &ui_theme;
	uint32_t scale = ui->scale;
	double s = scale_factor(scale);
	bool host = part == UI_HOST;
	PangoLayout *label = host ? ui->host : ui->layout_name;
	text_set(label, host ? content->hostname : content->input->layout);
	PangoRectangle logical;
	pango_layout_get_extents(label, NULL, &logical);
	double width =
		round(logical.width / (double)PANGO_SCALE +
			(2 * t->pill_pad + t->pill_icon + t->pill_gap) * s);
	double part_width = scale_physical(scale, rect->width);
	double left = host ? 0 : part_width - width;
	double bottom = scale_physical(scale, t->pill_height);
	ui_pill(cr, left, 0, left + width, bottom, scale, config->theme.panel,
		config->theme.border);
	double icon = t->pill_icon * s;
	double x = left + t->pill_pad * s;
	ui_set_source(cr, config->theme.text, 1);
	if (host) {
		icon_monitor(cr, x + icon / 2, bottom / 2, icon);
	} else {
		icon_keyboard(cr, x + icon / 2, bottom / 2, icon);
	}
	text_draw(cr, label, x + icon + t->pill_gap * s, bottom / 2);
}

// the level turns the warning colour at 20 % and the error colour at 10 %,
// but only on battery power
static struct color level_color(
	const struct config *config, const struct battery *battery) {
	if (!battery->charging && battery->percent <= 10) {
		return config->theme.error;
	}
	if (!battery->charging && battery->percent <= 20) {
		return config->theme.warning;
	}
	return config->theme.ok;
}

// the dot and an arc for each bar, all dim while not connected
static void draw_wifi(cairo_t *cr, const struct config *config,
	const struct wifi *wifi, double x, double y, double size) {
	for (int part = 0; part <= WIFI_BARS; part++) {
		bool lit = wifi->bars > 0 && part <= wifi->bars;
		ui_set_source(
			cr, lit ? config->theme.text : config->theme.dim, 1);
		icon_wifi(cr, x, y, size, part);
	}
}

void ui_draw_status_pill(struct ui *ui, cairo_t *cr) {
	const struct ui_content *content = ui->content;
	const struct config *config = content->config;
	const struct battery *battery = content->battery;
	const struct ui_theme *t = &ui_theme;
	uint32_t scale = ui->scale;
	double s = scale_factor(scale);
	double right = scale_physical(scale, ui_status_width(content));
	double bottom = scale_physical(scale, t->pill_height);
	ui_pill(cr, 0, 0, right, bottom, scale, config->theme.panel,
		config->theme.border);
	double icon = t->pill_icon * s;
	double x = t->pill_pad * s;
	if (ui_shows_battery(content)) {
		char label[8];
		snprintf(label, sizeof label, "%d%%", (int)battery->percent);
		text_set(ui->battery, label);
		PangoRectangle logical;
		pango_layout_get_extents(ui->battery, NULL, &logical);
		x += (t->status_room * s -
			     logical.width / (double)PANGO_SCALE) /
		     2;
	}
	if (ui_shows_wifi(content)) {
		draw_wifi(cr, config, content->wifi, x + icon / 2, bottom / 2,
			icon);
		x += icon + t->status_gap * s;
	}
	if (!ui_shows_battery(content)) {
		return;
	}
	ui_set_source(cr, config->theme.text, 1);
	icon_battery(cr, x + icon / 2, bottom / 2, icon);
	// too small for a bolt over the bar; the text still tells the level
	ui_set_source(cr, level_color(config, battery), 1);
	if (battery->charging) {
		icon_bolt(cr, x + icon / 2, bottom / 2, icon);
	} else {
		icon_battery_level(cr, x + icon / 2, bottom / 2, icon,
			battery->percent / 100.0);
	}
	ui_set_source(cr, config->theme.text, 1);
	text_draw(cr, ui->battery, x + icon + t->status_gap * s, bottom / 2);
}
