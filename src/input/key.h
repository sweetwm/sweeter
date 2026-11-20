#ifndef SWEETGREET_INPUT_KEY_H
#define SWEETGREET_INPUT_KEY_H

#include <stddef.h>
#include <xkbcommon/xkbcommon-compose.h>
#include <xkbcommon/xkbcommon.h>

enum key_action {
	KEY_NONE,
	KEY_TEXT,
	// text from a dead key or Compose sequence, which never repeats
	KEY_COMPOSED,
	KEY_BACKSPACE,
	KEY_CLEAR,
	KEY_SUBMIT,
	// Tab and Shift+Tab move the focus
	KEY_NEXT,
	KEY_PREVIOUS,
	KEY_UP,
	KEY_DOWN,
	KEY_LEFT,
	KEY_RIGHT,
};

enum { KEY_TEXT_SIZE = 64 };

enum key_action key_translate(struct xkb_state *state,
	struct xkb_compose_state *compose, xkb_keycode_t code, char *text,
	size_t size);

#endif
