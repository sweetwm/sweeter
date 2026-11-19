#ifndef SWEETGREET_UI_INTERNAL_H
#define SWEETGREET_UI_INTERNAL_H

#include <stdint.h>

#include "ui/ui.h"

struct config;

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
};

extern const struct ui_theme ui_theme;

// the clock part's height for the lines the config shows
int32_t ui_clock_height(const struct config *config);

#endif
