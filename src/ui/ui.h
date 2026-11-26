#ifndef SWEETER_UI_UI_H
#define SWEETER_UI_UI_H

#include <cairo.h>
#include <pango/pango.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "render/text.h"

struct avatar;
struct battery;
struct clock;
struct config;
struct conversation;
struct field;
struct frost;
struct frost_card;
struct input;
struct power;
struct sessions;
struct user;
struct users;
struct wifi;
struct worker;

// each part is its own subsurface, so a clock tick never redraws the card;
// later parts stack above earlier ones
enum ui_part {
	UI_CLOCK,
	UI_CARD,
	// the user switcher in the bottom left corner
	UI_USERS,
	// the power buttons in the bottom right corner, and their tooltip
	UI_POWER,
	// the hostname pill in the top left corner
	UI_HOST,
	// the keyboard layout pill in the top right corner, placed once a
	// keymap arrived, left of the status pill
	UI_LAYOUT,
	// the status pill in the top right corner, placed only with Wi-Fi or
	// a battery
	UI_STATUS,
	// the session menu, mapped while open
	UI_MENU,
	UI_PARTS,
};

// logical pixels on the window
struct ui_rect {
	int32_t x;
	int32_t y;
	int32_t width;
	int32_t height;
};

// what the pointer can press
enum ui_hit {
	UI_HIT_NONE,
	UI_HIT_EYE,
	UI_HIT_SUBMIT,
	UI_HIT_SELECTOR,
	// the menu's box, which a click leaves open
	UI_HIT_MENU,
	UI_HIT_MENU_ITEM,
	// item is the user, the list's count for Other user
	UI_HIT_USER,
	// item is the button, in the corner's order
	UI_HIT_POWER,
};

// what the UI shows, shared by every scale it is drawn at
struct ui_content {
	const struct config *config;
	struct clock *clock;
	const struct input *input;
	const struct conversation *conversation;
	const struct field *field;
	const struct user *user;
	const struct avatar *avatar;
	const struct sessions *sessions;
	const struct users *users;
	const struct power *power;
	const struct battery *battery;
	const struct wifi *wifi;
	// plain text, empty for no pill
	const char *hostname;
	// draws the background; NULL in a preview
	struct worker *worker;
	// the background blurred under the card, NULL until there is one
	const struct frost *frost;
	// a refused config file, empty for none
	const char *notice;
};

// enough to fill the field; more shows as an ellipsis
enum { UI_DOTS_MAX = 64 };

// shaped text and rasters at one scale
struct ui {
	const struct ui_content *content;
	uint32_t scale;
	PangoLayout *time;
	PangoLayout *date;
	PangoLayout *name;
	PangoLayout *initials;
	// a placeholder, a prompt, or text shown as typed
	PangoLayout *entry;
	// the dots of a hidden answer, larger and spaced apart
	PangoLayout *mask;
	PangoLayout *status;
	PangoLayout *session;
	PangoLayout *menu_head;
	PangoLayout *menu_item;
	PangoLayout *menu_tile;
	PangoLayout *menu_tag;
	PangoLayout *user_initial;
	PangoLayout *user_label;
	PangoLayout *tip;
	PangoLayout *host;
	PangoLayout *layout_name;
	PangoLayout *battery;
	// the time's digits at this scale, measured on first draw
	struct text_digits digits;
	cairo_surface_t *avatar;
	unsigned avatar_generation;
	// the picture could not be scaled at this scale: initials, no retry
	bool avatar_failed;
	// a dot per code point, three bytes each
	char dots[UI_DOTS_MAX * 3 + 1];
	// ui_menu_lift at the current place, where the menu's line goes
	int32_t menu_lift;
};

// one output's place in the compositor's space, in logical pixels
struct ui_output {
	struct ui_rect rect;
	const char *name;
};

// with the lid closed, an eDP or LVDS panel goes last
size_t ui_area(const struct ui_output *outputs, size_t count, const char *main,
	bool lid_closed, int32_t width, int32_t height, uint32_t scale,
	struct ui_rect *area);

size_t ui_tiles(const struct ui_output *outputs, size_t count, int32_t width,
	int32_t height, uint32_t scale, struct ui_rect *tiles);

// UI on an area
struct ui_view {
	struct ui_rect area;
	uint32_t zoom;
	uint32_t scale;
	int32_t step;
};

// area is in logical pixels on the window, on its physical grid, the zoom
// follows output.zoom
void ui_zoom(const struct ui_content *content, const struct ui_rect *area,
	uint32_t scale, struct ui_view *view);

// starts the clock when a line of it shows; logs failures
void ui_content_start(struct ui_content *content, struct clock *clock);

bool ui_shows(const struct ui_content *content, enum ui_part part);

bool ui_place(const struct ui_content *content, enum ui_part part,
	int32_t width, int32_t height, int32_t step, struct ui_rect *rect);

// how far the menu part's top sits above the selector's row
int32_t ui_menu_lift(const struct ui_content *content, int32_t width,
	int32_t height, int32_t step);

// the first call loads fontconfig, unless text_prepare already started it
struct ui *ui_create(const struct ui_content *content, uint32_t scale);

void ui_set_scale(struct ui *ui, uint32_t scale);

// where the card part at rect puts its frost and shadows on the background
void ui_frost_card(
	const struct ui_rect *rect, uint32_t scale, struct frost_card *card);

bool ui_draw(struct ui *ui, enum ui_part part, cairo_t *cr,
	const struct ui_rect *rect);

enum ui_hit ui_hit(const struct ui_content *content, enum ui_part part,
	const struct ui_rect *rect, double x, double y, size_t *item);

struct ui_cursor {
	int32_t size;
	int32_t tip;
};

struct ui_cursor ui_cursor(void);

// fills a square of the cursor's side at scale
void ui_draw_cursor(cairo_t *cr, const struct config *config, uint32_t scale);

void ui_destroy(struct ui *ui);

#endif
