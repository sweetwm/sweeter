#include <math.h>

#include "config/config.h"
#include "input/input.h"
#include "render/icon.h"
#include "render/text.h"
#include "sessions/sessions.h"
#include "ui/internal.h"
#include "ui/ui.h"
#include "wayland/scale.h"

struct ui_rect ui_selector_place(int32_t width) {
	struct ui_field field = ui_field_place(width, false);
	return (struct ui_rect){
		.x = field.box.x,
		.y = ui_theme.session_top,
		.width = field.box.width,
		.height = ui_theme.session_height,
	};
}

static double text_width(PangoLayout *layout) {
	PangoRectangle logical;
	pango_layout_get_extents(layout, NULL, &logical);
	return logical.width / (double)PANGO_SCALE;
}

// a whole-pixel line, inset by half so it stays sharp
static void outline(cairo_t *cr, double left, double top, double right,
	double bottom, double radius, double line) {
	double in = line / 2;
	ui_rounded(
		cr, left + in, top + in, right - in, bottom - in, radius - in);
	cairo_set_line_width(cr, line);
	cairo_stroke(cr);
}

// the pill under the field: window icon, the chosen session, a chevron
void ui_draw_selector(struct ui *ui, cairo_t *cr, const struct ui_rect *rect) {
	const struct ui_content *content = ui->content;
	const struct config *config = content->config;
	const struct session *session = sessions_chosen(content->sessions);
	if (!session) {
		return;
	}
	const struct ui_theme *t = &ui_theme;
	uint32_t scale = ui->scale;
	double s = scale_factor(scale);
	struct ui_rect box = ui_selector_place(rect->width);
	double left = scale_physical(scale, box.x);
	double top = scale_physical(scale, box.y);
	double right = scale_physical(scale, box.x + box.width);
	double bottom = scale_physical(scale, box.y + box.height);
	double radius = (bottom - top) / 2;
	bool focused = content->input->focus == INPUT_FOCUS_SESSION ||
		       content->input->session_hover;
	if (focused) {
		ui_glow(cr, left, top, right, bottom, scale,
			config->theme.accent);
	}
	ui_rounded(cr, left, top, right, bottom, radius);
	// the mockup's white at 5 %, from the border's 8 %
	ui_set_source(cr, config->theme.border, 0.6);
	cairo_fill(cr);
	ui_set_source(cr, focused ? config->theme.accent : config->theme.border,
		focused ? 0.55 : 1);
	outline(cr, left, top, right, bottom, radius, fmax(1, round(s)));

	double y = (top + bottom) / 2;
	double icon = t->session_icon * s;
	double x = left + t->session_pad * s;
	ui_set_source(cr, config->theme.muted, 1);
	icon_session(cr, x + icon / 2, y, icon);
	icon_chevron(cr, right - t->session_pad * s - icon / 2, y, icon,
		content->input->menu_open);
	text_set(ui->session, session->entry.name);
	ui_set_source(cr, config->theme.text, 1);
	text_draw(cr, ui->session, x + icon + t->session_gap * s, y);
}

// the letter tile, the name, and the tag at the right
static void draw_item(struct ui *ui, cairo_t *cr, size_t index, double x,
	double y, double width) {
	const struct ui_content *content = ui->content;
	const struct config *config = content->config;
	const struct ui_theme *t = &ui_theme;
	const struct session *session = &content->sessions->list[index];
	double s = scale_factor(ui->scale);
	double height = t->menu_item * s;
	double centre = y + height / 2;
	bool on = index == content->input->highlight;
	if (on) {
		ui_rounded(cr, x, y, x + width, y + height,
			t->menu_item_radius * s);
		ui_set_source(cr, config->theme.accent, 0.16);
		cairo_fill(cr);
	}

	double tile = t->tile_size * s;
	double tile_x = x + t->menu_item_pad * s;
	size_t colours = sizeof t->tiles / sizeof t->tiles[0];
	ui_rounded(cr, tile_x, centre - tile / 2, tile_x + tile,
		centre + tile / 2, t->tile_radius * s);
	ui_set_source(cr, t->tiles[index % colours], 1);
	cairo_fill(cr);
	char letter[5];
	text_set(ui->menu_tile, ui_initial(session->entry.name, letter));
	ui_set_source(cr, config->theme.field, 1);
	text_draw(cr, ui->menu_tile,
		tile_x + (tile - text_width(ui->menu_tile)) / 2, centre);

	// X11 sessions are not offered
	text_set(ui->menu_tag, session->console ? "TTY" : "Wayland");
	double tag_height = t->tag_height * s;
	double tag_right = x + width - t->menu_item_pad * s;
	double tag_left =
		tag_right - text_width(ui->menu_tag) - 2 * t->tag_pad * s;
	ui_rounded(cr, tag_left, centre - tag_height / 2, tag_right,
		centre + tag_height / 2, tag_height / 2);
	// the mockup's white at 6 %, from the border's 8 %
	ui_set_source(cr, on ? config->theme.accent : config->theme.border,
		on ? 0.14 : 0.75);
	cairo_fill(cr);
	ui_set_source(cr, on ? config->theme.accent : config->theme.dim, 1);
	text_draw(cr, ui->menu_tag, tag_left + t->tag_pad * s, centre);

	double gap = t->session_gap * s;
	double label = tile_x + tile + gap;
	pango_layout_set_width(ui->menu_item,
		(int)(fmax(1, tag_left - gap - label) * PANGO_SCALE));
	text_set(ui->menu_item, session->entry.name);
	ui_set_source(cr, config->theme.text, 1);
	text_draw(cr, ui->menu_item, label, centre);
}

// the box sits at the part's right edge; to its left, when the part is
// beside the card, a dashed line runs back to the selector
static int32_t box_left(const struct ui_rect *rect) {
	return rect->width > ui_theme.menu_width
		       ? rect->width - ui_theme.menu_width
		       : 0;
}

static void draw_connector(const struct ui *ui, cairo_t *cr, double length) {
	const struct ui_theme *t = &ui_theme;
	double s = scale_factor(ui->scale);
	double line = fmax(1, round(s));
	double row = ui->menu_lift + t->menu_raise + t->session_height / 2.0;
	double y = round(row * s) + line / 2;
	double dash = 3 * s;
	cairo_save(cr);
	cairo_set_dash(cr, &dash, 1, 0);
	cairo_move_to(cr, 0, y);
	cairo_line_to(cr, length, y);
	// the mockup's white at 18 %
	ui_set_source(cr, ui->content->config->theme.border, 2.25);
	cairo_set_line_width(cr, line);
	cairo_stroke(cr);
	cairo_restore(cr);
}

void ui_draw_menu(struct ui *ui, cairo_t *cr, const struct ui_rect *rect) {
	const struct ui_content *content = ui->content;
	const struct config *config = content->config;
	const struct ui_theme *t = &ui_theme;
	uint32_t scale = ui->scale;
	double s = scale_factor(scale);
	size_t first = 0;
	size_t rows = ui_menu_rows(content, rect->height, &first);
	int32_t box_x = box_left(rect);
	double left = scale_physical(scale, box_x);
	double right = scale_physical(scale, rect->width);
	double bottom = scale_physical(scale,
		2 * t->menu_pad + t->menu_head + (int32_t)rows * t->menu_item);
	if (box_x > 0) {
		draw_connector(ui, cr, left);
	}
	double radius = t->menu_radius * s;
	ui_rounded(cr, left, 0, right, bottom, radius);
	// opaque: with no blur behind it, the card it may cover would show
	struct color panel = config->theme.panel;
	panel.alpha = 0xff;
	ui_set_source(cr, panel, 1);
	cairo_fill(cr);
	ui_set_source(cr, config->theme.border, 1);
	outline(cr, left, 0, right, bottom, radius, fmax(1, round(s)));

	text_set(ui->menu_head, "SESSION");
	ui_set_source(cr, config->theme.dim, 1);
	text_draw(cr, ui->menu_head,
		left + (t->menu_pad + t->menu_item_pad) * s,
		(t->menu_pad + t->menu_head_centre) * s);
	double x = left + t->menu_pad * s;
	double width = right - left - 2 * t->menu_pad * s;
	for (size_t row = 0; row < rows; row++) {
		double y = (t->menu_pad + t->menu_head +
				   (double)row * t->menu_item) *
			   s;
		draw_item(ui, cr, first + row, x, y, width);
	}
}

enum ui_hit ui_hit_menu(const struct ui_content *content,
	const struct ui_rect *rect, double x, double y, size_t *item) {
	const struct ui_theme *t = &ui_theme;
	size_t first = 0;
	size_t rows = ui_menu_rows(content, rect->height, &first);
	int32_t left = box_left(rect);
	double items = t->menu_pad + t->menu_head;
	if (x < left || y < 0 ||
		y >= items + (double)rows * t->menu_item + t->menu_pad) {
		return UI_HIT_NONE;
	}
	if (x < left + t->menu_pad || x >= rect->width - t->menu_pad ||
		y < items || y >= items + (double)rows * t->menu_item) {
		return UI_HIT_MENU;
	}
	*item = first + (size_t)((y - items) / t->menu_item);
	return UI_HIT_MENU_ITEM;
}
