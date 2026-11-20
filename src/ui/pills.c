#include <math.h>

#include "config/config.h"
#include "input/input.h"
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
