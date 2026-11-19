#ifndef SWEETGREET_UI_INTERNAL_H
#define SWEETGREET_UI_INTERNAL_H

#include <cairo.h>
#include <stdbool.h>
#include <stdint.h>

#include "config/config.h"
#include "ui/ui.h"

// the mockup's geometry in logical pixels
struct ui_theme {
	int32_t clock_width;
	int32_t time_line;
	int32_t time_size;
	double time_tracking;
	int32_t date_gap;
	int32_t date_line;
	int32_t date_size;
	int32_t clock_card_gap;
	int32_t card_width;
	int32_t card_height;
	int32_t card_radius;
	// the avatar's part above the card's top edge
	int32_t card_overhang;
	double card_border;
	// the share of the spare height above the clock, in tenths
	int32_t top_share;
	// the card part, from the avatar's top edge
	int32_t card_padding;
	int32_t avatar_size;
	double avatar_ring;
	double avatar_border;
	int32_t initials_size;
	double name_centre;
	int32_t name_size;
	double login_centre;
	int32_t login_size;
	int32_t field_top;
	int32_t field_height;
	double field_border;
	double field_glow;
	int32_t field_pad_left;
	int32_t field_pad_right;
	int32_t field_gap;
	int32_t icon_size;
	int32_t eye_margin;
	int32_t text_inset;
	int32_t submit_size;
	int32_t arrow_size;
	int32_t entry_size;
	int32_t mask_size;
	double mask_spacing;
	double caret_width;
	int32_t caret_height;
	double caret_gap;
	double status_centre;
	int32_t status_size;
	int32_t caps_size;
	int32_t caps_gap;
};

extern const struct ui_theme ui_theme;

// the field in a card part this wide, logical pixels from the part's corner
struct ui_field {
	struct ui_rect box;
	double text_left;
	double text_right;
	// centres; eye_x is 0 without the eye
	double eye_x;
	double submit_x;
	double centre_y;
};

struct ui_field ui_field_place(int32_t width, bool eye);

// straight RGBA, the colour's alpha times alpha
void ui_set_source(cairo_t *cr, struct color color, double alpha);

void ui_rounded(cairo_t *cr, double left, double top, double right,
	double bottom, double radius);

// what sits on the panel: avatar, names, field and status line
bool ui_draw_card(struct ui *ui, cairo_t *cr, const struct ui_rect *rect);

// the one line under the field
void ui_draw_status(struct ui *ui, cairo_t *cr, int32_t width);

// the eye shows while the field hides what is typed and takes keys
bool ui_shows_eye(const struct ui_content *content);

// the clock part's height for the lines the config shows
int32_t ui_clock_height(const struct config *config);

#endif
