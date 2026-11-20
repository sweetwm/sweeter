#ifndef SWEETGREET_INPUT_INPUT_H
#define SWEETGREET_INPUT_INPUT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct conversation;
struct field;
struct keyboard;
struct secret;
struct sessions;
struct users;
struct xkb_compose_table;
struct xkb_context;
struct xkb_state;

// where Tab has put the keyboard, in Tab's order
enum input_focus {
	INPUT_FOCUS_FIELD,
	INPUT_FOCUS_SESSION,
	INPUT_FOCUS_USERS,
	INPUT_FOCUSES,
};

struct input {
	struct conversation *conversation;
	const struct field *field;
	struct sessions *sessions;
	const struct users *users;
	struct xkb_context *xkb;
	struct xkb_compose_table *compose;
	bool compose_loaded;
	// what the field holds, the login or an answer
	struct secret *secret;
	bool revealed;
	bool caps_lock;
	enum input_focus focus;
	// the session menu takes every key while open
	bool menu_open;
	size_t highlight;
	size_t user_highlight;
	// something the card shows changed; the loop takes it
	bool changed;
	// the menu opened, closed or moved its highlight
	bool menu_changed;
	// the switcher's focus or highlight moved
	bool users_changed;
	int repeat_fd;
	struct keyboard *repeat_keyboard;
	uint32_t repeat_key;
};

bool input_init(struct input *input, struct conversation *conversation,
	const struct field *field, struct sessions *sessions,
	const struct users *users);

void input_finish(struct input *input);

void input_press(struct input *input, struct keyboard *keyboard, uint32_t key);

void input_release(
	struct input *input, const struct keyboard *keyboard, uint32_t key);

// stops a repeat from this keyboard: on leave, a new keymap or its destroy
void input_forget(struct input *input, const struct keyboard *keyboard);

// the repeat timer is readable
void input_repeat(struct input *input);

// a key press or a modifier change on a keyboard with this state
void input_status(struct input *input, struct xkb_state *state);

// the pointer's submit button, the same as Enter
void input_submit(struct input *input);

void input_toggle_reveal(struct input *input);

// the pointer on the session selector
void input_toggle_menu(struct input *input);

void input_close_menu(struct input *input);

// a session from the menu, which closes
void input_choose(struct input *input, size_t index);

void input_pick_user(struct input *input, size_t index);

// the switcher's item for the conversation's login
size_t input_user_shown(const struct input *input);

#endif
