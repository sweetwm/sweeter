#ifndef SWEETGREET_RENDER_ICON_H
#define SWEETGREET_RENDER_ICON_H

#include <cairo.h>
#include <stdbool.h>

void icon_lock(cairo_t *cr, double x, double y, double size);

// struck through when slashed
void icon_eye(cairo_t *cr, double x, double y, double size, bool slashed);

void icon_arrow(cairo_t *cr, double x, double y, double size);

// the Caps Lock arrow
void icon_caps(cairo_t *cr, double x, double y, double size);

// a head and shoulders, for a card with no login yet
void icon_person(cairo_t *cr, double x, double y, double size);

// a window, for the session selector
void icon_session(cairo_t *cr, double x, double y, double size);

// a chevron pointing down, or up while what it opens is open
void icon_chevron(cairo_t *cr, double x, double y, double size, bool up);

// the switcher's Other user
void icon_plus(cairo_t *cr, double x, double y, double size);

#endif
