#include <math.h>

#include "config/config.h"
#include "input/input.h"
#include "power/power.h"
#include "render/icon.h"
#include "render/text.h"
#include "ui/internal.h"
#include "ui/ui.h"
#include "wayland/scale.h"

// the buttons sit in the part's bottom right corner, inside the margin
static int32_t button_left(const struct ui_rect *rect, size_t count, size_t i) {
	const struct ui_theme *t = &ui_theme;
	return rect->width - t->power_margin - ui_power_buttons(count) +
	       (int32_t)i * (t->power_item + t->power_gap);
}

static int32_t button_top(const struct ui_rect *rect) {
	return rect->height - ui_theme.power_margin - ui_theme.power_item;
}

// the armed button, else the hovered one, else the focused one
static size_t tip_button(const struct ui_content *content) {
	const struct power *power = content->power;
	const struct input *input = content->input;
	if (power->armed < power->count) {
		return power->armed;
	}
	if (input->power_hover >= 0 &&
		(size_t)input->power_hover < power->count) {
		return (size_t)input->power_hover;
	}
	if (input->focus == INPUT_FOCUS_POWER) {
		return input->power_highlight;
	}
	return power->count;
}

static bool lit(const struct ui_content *content, size_t i) {
	const struct input *input = content->input;
	return i == content->power->armed || (int)i == input->power_hover ||
	       (input->focus == INPUT_FOCUS_POWER &&
		       i == input->power_highlight);
}

static struct color fade(struct color color, double alpha) {
	color.alpha = (uint8_t)lround(color.alpha * alpha);
	return color;
}

// the mockup's hovered shut down button, in red for the actions that confirm
static void draw_button(
	struct ui *ui, cairo_t *cr, const struct ui_rect *rect, size_t i) {
	const struct ui_content *content = ui->content;
	const struct config *config = content->config;
	const struct ui_theme *t = &ui_theme;
	const struct power *power = content->power;
	enum power_action action = power->shown[i];
	uint32_t scale = ui->scale;
	double left = scale_physical(scale, button_left(rect, power->count, i));
	double top = scale_physical(scale, button_top(rect));
	double size = scale_physical(scale, t->power_item);
	const struct input *input = content->input;
	if (input->focus == INPUT_FOCUS_POWER && i == input->power_highlight) {
		ui_glow(cr, left, top, left + size, top + size, scale,
			config->theme.accent);
	}
	bool on = lit(content, i);
	struct color tint = action == POWER_SUSPEND ? config->theme.accent
						    : config->theme.error;
	ui_pill(cr, left, top, left + size, top + size, scale,
		on ? fade(tint, t->power_tint) : config->theme.panel,
		on ? fade(tint, t->power_tint_border) : config->theme.border);
	ui_set_source(cr, on ? tint : config->theme.text, 1);
	double x = left + size / 2;
	double y = top + size / 2;
	double icon = t->power_icon * scale_factor(scale);
	if (action == POWER_SUSPEND) {
		icon_moon(cr, x, y, icon);
	} else if (action == POWER_REBOOT) {
		icon_reboot(cr, x, y, icon);
	} else {
		icon_power(cr, x, y, icon);
	}
}

// above its button, moved in to stay on the part
static void draw_tip(
	struct ui *ui, cairo_t *cr, const struct ui_rect *rect, size_t i) {
	const struct ui_content *content = ui->content;
	const struct config *config = content->config;
	const struct ui_theme *t = &ui_theme;
	const struct power *power = content->power;
	enum power_action action = power->shown[i];
	uint32_t scale = ui->scale;
	double s = scale_factor(scale);
	bool armed = i == power->armed;
	text_set(ui->tip, !armed ? power_label(action)
			  : action == POWER_REBOOT
				  ? "Press again to reboot"
				  : "Press again to shut down");
	PangoRectangle logical;
	pango_layout_get_extents(ui->tip, NULL, &logical);
	double width =
		round(logical.width / (double)PANGO_SCALE + 2 * t->tip_pad * s);
	double part = scale_physical(scale, rect->width);
	double centre =
		scale_physical(scale, button_left(rect, power->count, i)) +
		scale_physical(scale, t->power_item) / 2.0;
	double left = fmax(0, fmin(round(centre - width / 2), part - width));
	double bottom = scale_physical(scale, button_top(rect) - t->tip_gap);
	double top = bottom - scale_physical(scale, t->tip_height);
	// opaque, as the menu: nothing is blurred behind it
	struct color panel = config->theme.panel;
	panel.alpha = 0xff;
	ui_pill(cr, left, top, left + width, bottom, scale, panel,
		config->theme.border);
	ui_set_source(cr, armed ? config->theme.error : config->theme.text, 1);
	text_draw(cr, ui->tip, left + t->tip_pad * s, (top + bottom) / 2);
}

void ui_draw_power(struct ui *ui, cairo_t *cr, const struct ui_rect *rect) {
	const struct power *power = ui->content->power;
	for (size_t i = 0; i < power->count; i++) {
		draw_button(ui, cr, rect, i);
	}
	size_t tip = tip_button(ui->content);
	if (tip < power->count) {
		draw_tip(ui, cr, rect, tip);
	}
}

// the round buttons only; the tooltip's room is not a control
enum ui_hit ui_hit_power(const struct ui_content *content,
	const struct ui_rect *rect, double x, double y, size_t *item) {
	const struct ui_theme *t = &ui_theme;
	const struct power *power = content->power;
	double radius = t->power_item / 2.0;
	double centre_y = button_top(rect) + radius;
	for (size_t i = 0; i < power->count; i++) {
		double centre_x = button_left(rect, power->count, i) + radius;
		if (hypot(x - centre_x, y - centre_y) <= radius) {
			*item = i;
			return UI_HIT_POWER;
		}
	}
	return UI_HIT_NONE;
}
