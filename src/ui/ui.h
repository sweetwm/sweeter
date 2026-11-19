#ifndef SWEETGREET_UI_UI_H
#define SWEETGREET_UI_UI_H

#include <cairo.h>
#include <pango/pango.h>
#include <stdbool.h>
#include <stdint.h>

#include "render/text.h"

struct clock;
struct config;

// each part is its own subsurface, so a clock tick never redraws the card
enum ui_part {
	UI_CLOCK,
	UI_CARD,
	UI_PARTS,
};

// logical pixels on the window
struct ui_rect {
	int32_t x;
	int32_t y;
	int32_t width;
	int32_t height;
};

// what the UI shows, shared by every scale it is drawn at
struct ui_content {
	const struct config *config;
	struct clock *clock;
};

// shaped text at one scale
struct ui {
	const struct ui_content *content;
	uint32_t scale;
	PangoLayout *time;
	PangoLayout *date;
	// the time's digits at this scale, measured on first draw
	struct text_digits digits;
};

// starts the clock when a line of it shows; logs failures
void ui_content_start(struct ui_content *content, struct clock *clock);

bool ui_shows(const struct ui_content *content, enum ui_part part);

// false when the part has no room on a window this size
bool ui_place(const struct ui_content *content, enum ui_part part,
	int32_t width, int32_t height, uint32_t scale, struct ui_rect *rect);

// the first call loads fontconfig, unless text_prepare already started it
struct ui *ui_create(const struct ui_content *content, uint32_t scale);

void ui_set_scale(struct ui *ui, uint32_t scale);

// cr is in physical pixels at the part's top left; rect is where
// ui_place put the part
bool ui_draw(struct ui *ui, enum ui_part part, cairo_t *cr,
	const struct ui_rect *rect);

void ui_destroy(struct ui *ui);

#endif
