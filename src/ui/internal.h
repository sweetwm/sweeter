#ifndef SWEETER_UI_INTERNAL_H
#define SWEETER_UI_INTERNAL_H

#include <cairo.h>
#include <stdbool.h>
#include <stdint.h>

#include "config/config.h"
#include "ui/ui.h"

// the mockup's geometry in UI units, logical pixels at zoom 1
struct ui_theme {
	// the area the mockup is drawn for; a larger one zooms the UI
	int32_t zoom_width;
	int32_t zoom_height;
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
	// the glass's blur and the shadows, as sigmas: half the CSS radius
	double frost_sigma;
	double card_shadow_y;
	double card_shadow_sigma;
	double avatar_shadow_y;
	double avatar_shadow_sigma;
	double shadow_alpha;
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
	// the session selector, from the avatar's top edge
	int32_t session_top;
	int32_t session_height;
	int32_t session_pad;
	int32_t session_icon;
	int32_t session_gap;
	int32_t session_size;
	// the menu: beside the card, a connector, then the box
	int32_t menu_gap;
	int32_t menu_width;
	// its top above the selector's
	int32_t menu_raise;
	int32_t menu_pad;
	int32_t menu_radius;
	int32_t menu_head;
	int32_t menu_head_size;
	double menu_head_centre;
	double menu_head_tracking;
	int32_t menu_item;
	int32_t menu_item_pad;
	int32_t menu_item_radius;
	int32_t menu_item_size;
	int32_t tile_size;
	int32_t tile_radius;
	int32_t tile_text;
	int32_t tag_size;
	int32_t tag_pad;
	int32_t tag_height;
	// the letter tiles, one after another down the menu
	struct color tiles[5];
	// the switcher, from the window's bottom left corner
	int32_t users_left;
	int32_t users_bottom;
	int32_t users_height;
	// from the pill's edge to the first disc, border included
	int32_t users_pad;
	int32_t users_pad_right;
	int32_t users_item;
	int32_t users_gap;
	double users_ring;
	int32_t users_initial_size;
	int32_t users_label_gap;
	int32_t users_label_size;
	// room kept for the label, which the layout cannot measure
	int32_t users_label_room;
	// each user's disc and initial, one after another
	struct color user_tints[3][2];
	// the power buttons, from the window's bottom right corner
	int32_t power_right;
	int32_t power_bottom;
	int32_t power_item;
	int32_t power_gap;
	int32_t power_icon;
	// room around the buttons for the focus glow
	int32_t power_margin;
	// a hovered, focused or armed button's tint over the panel
	double power_tint;
	double power_tint_border;
	// the tooltip above a button
	int32_t tip_height;
	int32_t tip_gap;
	int32_t tip_size;
	int32_t tip_pad;
	// the widest tooltip, which the layout cannot measure
	int32_t tip_room;
	// the hostname and layout pills, from the window's top corners
	int32_t pill_top;
	int32_t pill_side;
	int32_t pill_height;
	// from the pill's edge to the icon, border included
	int32_t pill_pad;
	int32_t pill_icon;
	int32_t pill_gap;
	int32_t pill_size;
	// room kept for the label, which the layout cannot measure
	int32_t pill_room;
	// between the pills of the top right corner
	int32_t pills_gap;
	// the status pill's icons and text, apart, and the room for 100%
	int32_t status_gap;
	int32_t status_room;
	// the pointer's arrow, drawn by us where the compositor's cannot zoom
	int32_t cursor_size;
	int32_t cursor_tip;
	double cursor_line;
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

// a pill, or a disc in a square box, with its border inside the edge
void ui_pill(cairo_t *cr, double left, double top, double right, double bottom,
	uint32_t scale, struct color fill, struct color border);

// the soft ring around a focused pill, in physical pixels
void ui_glow(cairo_t *cr, double left, double top, double right, double bottom,
	uint32_t scale, struct color color);

// the first character of a name, upper-cased when it is ASCII
const char *ui_initial(const char *name, char out[5]);

// what sits on the panel: avatar, names, field and status line
bool ui_draw_card(struct ui *ui, cairo_t *cr, const struct ui_rect *rect);

// the one line under the field
void ui_draw_status(struct ui *ui, cairo_t *cr, int32_t width);

// the eye shows while the field hides what is typed and takes keys
bool ui_shows_eye(const struct ui_content *content);

// the session row under the field, nothing without a session
void ui_draw_selector(struct ui *ui, cairo_t *cr, const struct ui_rect *rect);

void ui_draw_menu(struct ui *ui, cairo_t *cr, const struct ui_rect *rect);

// the selector's box in a card part this wide
struct ui_rect ui_selector_place(int32_t width);

size_t ui_menu_rows(
	const struct ui_content *content, int32_t height, size_t *first);

enum ui_hit ui_hit_menu(const struct ui_content *content,
	const struct ui_rect *rect, double x, double y, size_t *item);

void ui_draw_users(struct ui *ui, cairo_t *cr, const struct ui_rect *rect);

// the part's width for this many users
int32_t ui_users_width(size_t count);

enum ui_hit ui_hit_users(const struct ui_content *content,
	const struct ui_rect *rect, double x, double y, size_t *item);

void ui_draw_power(struct ui *ui, cairo_t *cr, const struct ui_rect *rect);

// the buttons' row, without the margin
int32_t ui_power_buttons(size_t count);

// the part's width for this many buttons
int32_t ui_power_width(size_t count);

enum ui_hit ui_hit_power(const struct ui_content *content,
	const struct ui_rect *rect, double x, double y, size_t *item);

// the part's width, the label's room included
int32_t ui_pill_width(void);

// the hostname or the layout pill
void ui_draw_pill(struct ui *ui, enum ui_part part, cairo_t *cr,
	const struct ui_rect *rect);

bool ui_shows_wifi(const struct ui_content *content);

bool ui_shows_battery(const struct ui_content *content);

// the part's width, as wide as the pill, 0 when it shows nothing
int32_t ui_status_width(const struct ui_content *content);

// Wi-Fi and the battery's level, as wide as its part so a level never
// changes its size
void ui_draw_status_pill(struct ui *ui, cairo_t *cr);

// the clock part's height for the lines the config shows
int32_t ui_clock_height(const struct config *config);

#endif
