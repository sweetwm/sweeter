#ifndef SWEETGREET_INPUT_COMPOSE_H
#define SWEETGREET_INPUT_COMPOSE_H

#include <xkbcommon/xkbcommon-compose.h>

// the locale's table, NULL (logged) when there is none or a user's Compose
// file is not a regular file
struct xkb_compose_table *compose_load(struct xkb_context *xkb);

#endif
