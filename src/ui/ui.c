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
	double s = scale_factor(ui->scale);
	text_set_font(ui->time, config->theme.clock_font,
		ui_theme.time_size * s, ui_theme.clock_width * s);
	text_set_spacing(ui->time, ui_theme.time_tracking * s);
	ui->digits = (struct text_digits){0};
	text_set_font(ui->date, config->theme.font, ui_theme.date_size * s,
		ui_theme.clock_width * s);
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
	};
	if (!ui->time || !ui->date) {
		log_error("failed to create the UI's text layouts");
		ui_destroy(ui);
		return NULL;
	}
	set_fonts(ui);
	return ui;
}

void ui_set_scale(struct ui *ui, uint32_t scale) {
	if (scale != ui->scale) {
		ui->scale = scale;
		set_fonts(ui);
	}
}

void ui_destroy(struct ui *ui) {
	if (!ui) {
		return;
	}
	PangoLayout *layouts[] = {ui->time, ui->date};
	for (size_t i = 0; i < sizeof layouts / sizeof layouts[0]; i++) {
		if (layouts[i]) {
			g_object_unref(layouts[i]);
		}
	}
	free(ui);
}
