#ifndef SWEETER_RENDER_ICON_H
#define SWEETER_RENDER_ICON_H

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

// the power buttons: suspend, reboot and shut down
void icon_moon(cairo_t *cr, double x, double y, double size);

void icon_reboot(cairo_t *cr, double x, double y, double size);

void icon_power(cairo_t *cr, double x, double y, double size);

// the hostname pill
void icon_monitor(cairo_t *cr, double x, double y, double size);

// the keyboard layout pill
void icon_keyboard(cairo_t *cr, double x, double y, double size);

// part 0 is the dot, 1 to 3 the arcs from the inside out
void icon_wifi(cairo_t *cr, double x, double y, double size, int part);

void icon_battery(cairo_t *cr, double x, double y, double size);

void icon_battery_level(
	cairo_t *cr, double x, double y, double size, double level);

void icon_bolt(cairo_t *cr, double x, double y, double size);

#endif
