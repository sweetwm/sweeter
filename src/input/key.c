#include "input/key.h"

#include <stdbool.h>
#include <string.h>

#include "utf8.h"

// control characters, Ctrl+letter among them, never go into the field
static enum key_action take(
	enum key_action action, int length, char *text, size_t size) {
	if (length <= 0 || (size_t)length >= size ||
		!utf8_is_plain(text, (size_t)length)) {
		explicit_bzero(text, size);
		return KEY_NONE;
	}
	return action;
}

// a key that ends or breaks a sequence is used up by it, as in other
// xkbcommon clients
static bool composes(struct xkb_compose_state *compose, xkb_keysym_t sym,
	enum key_action *action, char *text, size_t size) {
	if (!compose || xkb_compose_state_feed(compose, sym) !=
				XKB_COMPOSE_FEED_ACCEPTED) {
		return false;
	}
	enum xkb_compose_status status = xkb_compose_state_get_status(compose);
	if (status == XKB_COMPOSE_NOTHING) {
		return false;
	}
	*action = KEY_NONE;
	if (status == XKB_COMPOSE_COMPOSED) {
		int length = xkb_compose_state_get_utf8(compose, text, size);
		*action = take(KEY_COMPOSED, length, text, size);
	}
	if (status != XKB_COMPOSE_COMPOSING) {
		xkb_compose_state_reset(compose);
	}
	return true;
}

enum key_action key_translate(struct xkb_state *state,
	struct xkb_compose_state *compose, xkb_keycode_t code, char *text,
	size_t size) {
	xkb_keysym_t sym = xkb_state_key_get_one_sym(state, code);
	bool ctrl = xkb_state_mod_name_is_active(state, XKB_MOD_NAME_CTRL,
			    XKB_STATE_MODS_EFFECTIVE) > 0;
	enum key_action action = KEY_NONE;
	if (sym == XKB_KEY_Return || sym == XKB_KEY_KP_Enter) {
		action = KEY_SUBMIT;
	} else if (sym == XKB_KEY_Escape ||
		   (ctrl && (sym == XKB_KEY_u || sym == XKB_KEY_U)) ||
		   // a word delete would show where a hidden field's spaces are
		   (ctrl && sym == XKB_KEY_BackSpace)) {
		action = KEY_CLEAR;
	} else if (sym == XKB_KEY_Tab) {
		action = KEY_NEXT;
	} else if (sym == XKB_KEY_ISO_Left_Tab) {
		action = KEY_PREVIOUS;
	} else if (sym == XKB_KEY_Up || sym == XKB_KEY_KP_Up) {
		action = KEY_UP;
	} else if (sym == XKB_KEY_Down || sym == XKB_KEY_KP_Down) {
		action = KEY_DOWN;
	} else if (sym == XKB_KEY_Left || sym == XKB_KEY_KP_Left) {
		action = KEY_LEFT;
	} else if (sym == XKB_KEY_Right || sym == XKB_KEY_KP_Right) {
		action = KEY_RIGHT;
	}
	if (action != KEY_NONE) {
		if (compose) {
			xkb_compose_state_reset(compose);
		}
		return action;
	}
	// Backspace cancels a pending dead key instead of deleting
	if (composes(compose, sym, &action, text, size)) {
		return action;
	}
	if (sym == XKB_KEY_BackSpace) {
		return KEY_BACKSPACE;
	}
	int length = xkb_state_key_get_utf8(state, code, text, size);
	return take(KEY_TEXT, length, text, size);
}
