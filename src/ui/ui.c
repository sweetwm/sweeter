#include "ui/ui.h"

#include <stdlib.h>

#include "config/config.h"
#include "log.h"
#include "render/text.h"
#include "ui/clock.h"
#include "ui/internal.h"
#include "wayland/scale.h"

void ui_content_start(struct ui_content *content, struct clock *clock) {
	const struct config *config = content->config;
	content->clock = clock;
	const char *time = config->clock.enabled ? config->clock.format : NULL;
	const char *date = config->date.enabled ? config->date.format : NULL;
	if ((time || date) && !clock_start(clock, time, date)) {
		log_warn("showing no clock");
	}
}

static void set_fonts(struct ui *ui) {
	const struct config *config = ui->content->config;
	const char *font = config->theme.font;
	double s = scale_factor(ui->scale);
	text_set_font(ui->time, config->theme.clock_font,
		ui_theme.time_size * s, ui_theme.clock_width * s);
	text_set_spacing(ui->time, ui_theme.time_tracking * s);
	ui->digits = (struct text_digits){0};
	text_set_font(ui->date, font, ui_theme.date_size * s,
		ui_theme.clock_width * s);
	// the card's text column, inside its padding
	double column = (ui_theme.card_width - 2 * ui_theme.card_padding) * s;
	text_set_font(ui->name, font, ui_theme.name_size * s, column);
	text_set_weight(ui->name, PANGO_WEIGHT_SEMIBOLD);
	text_set_font(ui->login, font, ui_theme.login_size * s, column);
	text_set_font(ui->initials, font, ui_theme.initials_size * s,
		ui_theme.avatar_size * s);
	text_set_weight(ui->initials, PANGO_WEIGHT_SEMIBOLD);
	// the field sets its own width, which depends on the eye
	text_set_font(ui->entry, font, ui_theme.entry_size * s, column);
	text_set_font(ui->mask, font, ui_theme.mask_size * s, column);
	text_set_spacing(ui->mask, ui_theme.mask_spacing * s);
	text_set_font(ui->status, font, ui_theme.status_size * s, column);
	const struct ui_theme *t = &ui_theme;
	double label =
		column -
		2.0 * (t->session_pad + t->session_icon + t->session_gap) * s;
	text_set_font(ui->session, font, t->session_size * s, label);
	double menu = t->menu_width * s;
	text_set_font(ui->menu_head, font, t->menu_head_size * s, menu);
	text_set_weight(ui->menu_head, PANGO_WEIGHT_SEMIBOLD);
	text_set_spacing(ui->menu_head, t->menu_head_tracking * s);
	// the label's width depends on the tag beside it
	text_set_font(ui->menu_item, font, t->menu_item_size * s, menu);
	text_set_font(ui->menu_tile, font, t->tile_text * s, t->tile_size * s);
	text_set_weight(ui->menu_tile, PANGO_WEIGHT_BOLD);
	text_set_font(ui->menu_tag, font, t->tag_size * s, menu);
	text_set_font(ui->user_initial, font, t->users_initial_size * s,
		t->users_item * s);
	text_set_weight(ui->user_initial, PANGO_WEIGHT_SEMIBOLD);
	text_set_font(ui->user_label, font, t->users_label_size * s,
		t->users_label_room * s);
	text_set_font(ui->tip, font, t->tip_size * s,
		(t->tip_room - 2 * t->tip_pad) * s);
	text_set_font(ui->host, font, t->pill_size * s, t->pill_room * s);
	text_set_font(
		ui->layout_name, font, t->pill_size * s, t->pill_room * s);
	text_set_font(ui->battery, font, t->pill_size * s, t->status_room * s);
}

struct ui *ui_create(const struct ui_content *content, uint32_t scale) {
	struct ui *ui = calloc(1, sizeof *ui);
	if (!ui) {
		log_error("out of memory allocating the UI");
		return NULL;
	}
	*ui = (struct ui){
		.content = content,
		.scale = scale,
		.time = text_layout_create(),
		.date = text_layout_create(),
		.name = text_layout_create(),
		.login = text_layout_create(),
		.initials = text_layout_create(),
		.entry = text_layout_create(),
		.mask = text_layout_create(),
		.status = text_layout_create(),
		.session = text_layout_create(),
		.menu_head = text_layout_create(),
		.menu_item = text_layout_create(),
		.menu_tile = text_layout_create(),
		.menu_tag = text_layout_create(),
		.user_initial = text_layout_create(),
		.user_label = text_layout_create(),
		.tip = text_layout_create(),
		.host = text_layout_create(),
		.layout_name = text_layout_create(),
		.battery = text_layout_create(),
	};
	PangoLayout *layouts[] = {ui->time, ui->date, ui->name, ui->login,
		ui->initials, ui->entry, ui->mask, ui->status, ui->session,
		ui->menu_head, ui->menu_item, ui->menu_tile, ui->menu_tag,
		ui->user_initial, ui->user_label, ui->tip, ui->host,
		ui->layout_name, ui->battery};
	for (size_t i = 0; i < sizeof layouts / sizeof layouts[0]; i++) {
		if (!layouts[i]) {
			log_error("failed to create the UI's text layouts");
			ui_destroy(ui);
			return NULL;
		}
	}
	// PAM explains a lockout in two texts, so the status line wraps once
	pango_layout_set_wrap(ui->status, PANGO_WRAP_WORD_CHAR);
	pango_layout_set_height(ui->status, -2);
	pango_layout_set_alignment(ui->status, PANGO_ALIGN_CENTER);
	set_fonts(ui);
	return ui;
}

void ui_set_scale(struct ui *ui, uint32_t scale) {
	if (scale != ui->scale) {
		ui->scale = scale;
		set_fonts(ui);
		cairo_surface_destroy(ui->avatar);
		ui->avatar = NULL;
	}
}

void ui_destroy(struct ui *ui) {
	if (!ui) {
		return;
	}
	PangoLayout *layouts[] = {ui->time, ui->date, ui->name, ui->login,
		ui->initials, ui->entry, ui->mask, ui->status, ui->session,
		ui->menu_head, ui->menu_item, ui->menu_tile, ui->menu_tag,
		ui->user_initial, ui->user_label, ui->tip, ui->host,
		ui->layout_name, ui->battery};
	for (size_t i = 0; i < sizeof layouts / sizeof layouts[0]; i++) {
		if (layouts[i]) {
			g_object_unref(layouts[i]);
		}
	}
	cairo_surface_destroy(ui->avatar);
	free(ui);
}
