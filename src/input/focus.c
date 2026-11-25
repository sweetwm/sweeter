#include <string.h>

#include "accounts/users.h"
#include "greetd/conversation.h"
#include "input/input.h"
#include "input/internal.h"
#include "power/power.h"
#include "sessions/sessions.h"

size_t input_user_shown(const struct input *input) {
	return users_find(input->users, input->conversation->user);
}

static void set_focus(struct input *input, enum input_focus focus) {
	if (focus == input->focus) {
		return;
	}
	if (focus == INPUT_FOCUS_USERS) {
		input->user_highlight = input_user_shown(input);
	}
	if (focus == INPUT_FOCUS_POWER) {
		input->power_highlight = 0;
	}
	input->users_changed |=
		focus == INPUT_FOCUS_USERS || input->focus == INPUT_FOCUS_USERS;
	input->power_changed |=
		focus == INPUT_FOCUS_POWER || input->focus == INPUT_FOCUS_POWER;
	input->focus = focus;
	input->changed = true;
}

static bool skipped(const struct input *input, enum input_focus focus) {
	return input->hidden[focus] ||
	       (focus == INPUT_FOCUS_SESSION && input->sessions->count == 0) ||
	       (focus == INPUT_FOCUS_POWER && input->power->count == 0);
}

// Tab's order, without a control that has nothing to show
static void move_focus(struct input *input, bool back) {
	enum input_focus focus = input->focus;
	do {
		focus = (enum input_focus)(
			(focus + (back ? INPUT_FOCUSES - 1 : 1)) %
			INPUT_FOCUSES);
	} while (skipped(input, focus));
	set_focus(input, focus);
}

bool input_place(struct input *input, bool users, bool power) {
	input->hidden[INPUT_FOCUS_USERS] = !users;
	input->hidden[INPUT_FOCUS_POWER] = !power;
	if (!power) {
		input->power_changed |= power_disarm(input->power);
	}
	if (!input->hidden[input->focus]) {
		return false;
	}
	set_focus(input, INPUT_FOCUS_FIELD);
	return true;
}

void input_pick_user(struct input *input, size_t index) {
	const struct users *users = input->users;
	const char *login =
		index < users->count ? users->list[index].login : "";
	if (conversation_switch(input->conversation, login, strlen(login))) {
		input_clear(input);
	}
	set_focus(input, INPUT_FOCUS_FIELD);
}

// true when the highlight moved, so a held arrow repeats
static bool users_key(
	struct input *input, enum key_action action, bool repeat) {
	size_t old = input->user_highlight;
	if (action == KEY_LEFT || action == KEY_UP) {
		input->user_highlight -= old > 0;
	} else if (action == KEY_RIGHT || action == KEY_DOWN) {
		input->user_highlight += old < input->users->count;
	} else if (!repeat) {
		input_pick_user(input, old);
	}
	input->users_changed |= input->user_highlight != old;
	return input->user_highlight != old;
}

void input_press_power(struct input *input, size_t button) {
	enum power_action failed = input->power->failed;
	input->power_changed |= power_press(input->power, button);
	// the status line shows a failure, or stops showing one
	input->changed |= input->power->failed != failed;
}

void input_hover_user(struct input *input, int index) {
	if (index != input->user_hover) {
		input->user_hover = index;
		input->users_changed = true;
	}
}

void input_hover_power(struct input *input, int button) {
	if (button != input->power_hover) {
		input->power_hover = button;
		input->power_changed = true;
	}
}

// the same keys as the switcher's; a held Enter is one press
static bool power_key(
	struct input *input, enum key_action action, bool repeat) {
	size_t old = input->power_highlight;
	if (action == KEY_LEFT || action == KEY_UP) {
		input->power_highlight -= old > 0;
	} else if (action == KEY_RIGHT || action == KEY_DOWN) {
		input->power_highlight += old + 1 < input->power->count;
	} else if (!repeat) {
		input_press_power(input, old);
	}
	input->power_changed |= input->power_highlight != old;
	return input->power_highlight != old;
}

bool input_focus_key(struct input *input, enum key_action action, bool repeat,
	bool *repeats) {
	if (action == KEY_NEXT || action == KEY_PREVIOUS) {
		move_focus(input, action == KEY_PREVIOUS);
		return true;
	}
	if (input->focus == INPUT_FOCUS_FIELD) {
		return false;
	}
	switch (action) {
	case KEY_SUBMIT:
	case KEY_UP:
	case KEY_DOWN:
	case KEY_LEFT:
	case KEY_RIGHT:
		if (input->focus == INPUT_FOCUS_USERS) {
			*repeats = users_key(input, action, repeat);
		} else if (input->focus == INPUT_FOCUS_POWER) {
			*repeats = power_key(input, action, repeat);
		} else if (action != KEY_LEFT && action != KEY_RIGHT) {
			input_open_menu(input);
		}
		return true;
	case KEY_TEXT:
	case KEY_COMPOSED:
	case KEY_BACKSPACE:
		set_focus(input, INPUT_FOCUS_FIELD);
		return false;
	case KEY_NONE:
	case KEY_CLEAR:
	case KEY_NEXT:
	case KEY_PREVIOUS:
		break;
	}
	return false;
}
