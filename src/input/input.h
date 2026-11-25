#ifndef SWEETER_INPUT_INPUT_H
#define SWEETER_INPUT_INPUT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct conversation;
struct field;
struct keyboard;
struct power;
struct secret;
struct sessions;
struct symbols;
struct users;
struct xkb_compose_table;
struct xkb_context;
struct xkb_state;

// where Tab has put the keyboard, in Tab's order
enum input_focus {
	INPUT_FOCUS_FIELD,
	INPUT_FOCUS_SESSION,
	INPUT_FOCUS_USERS,
	INPUT_FOCUS_POWER,
	INPUT_FOCUSES,
};

enum {
	// the avatar or button the pointer is on: none
	INPUT_HOVER_NONE = -1,
	INPUT_LAYOUT_SIZE = 64,
};

struct input {
	struct conversation *conversation;
	const struct field *field;
	struct sessions *sessions;
	const struct users *users;
	struct power *power;
	struct xkb_context *xkb;
	struct xkb_compose_table *compose;
	bool compose_loaded;
	// what the field holds, the login or an answer
	struct secret *secret;
	bool revealed;
	bool caps_lock;
	enum input_focus focus;
	// a control whose part the window left off screen, which Tab skips
	bool hidden[INPUT_FOCUSES];
	// the session menu takes every key while open
	bool menu_open;
	size_t highlight;
	size_t user_highlight;
	size_t power_highlight;
	// the pointer's ring, apart from the focus so Enter never follows it
	bool session_hover;
	int user_hover;
	int power_hover;
	// the keymap's layouts, and the active one's code or name as plain text
	uint32_t layouts;
	char layout[INPUT_LAYOUT_SIZE];
	// something the card shows changed; the loop takes it
	bool changed;
	// the menu opened, closed or moved its highlight
	bool menu_changed;
	// the switcher's focus, highlight or hover moved
	bool users_changed;
	// the power corner's focus, highlight, hover or confirm changed
	bool power_changed;
	// the active layout or the number of layouts changed
	bool layout_changed;
	int repeat_fd;
	struct keyboard *repeat_keyboard;
	uint32_t repeat_key;
};

bool input_init(struct input *input, struct conversation *conversation,
	const struct field *field, struct sessions *sessions,
	const struct users *users, struct power *power);

void input_finish(struct input *input);

// parses the locale's Compose file once, a cold read is slow on a spinning disk
void input_load_compose(struct input *input);

void input_press(struct input *input, struct keyboard *keyboard, uint32_t key);

void input_release(
	struct input *input, const struct keyboard *keyboard, uint32_t key);

// stops a repeat from this keyboard: on leave, a new keymap or its destroy
void input_forget(struct input *input, const struct keyboard *keyboard);

// the repeat timer is readable
void input_repeat(struct input *input);

// a key press or a modifier change on a keyboard with this state
void input_status(struct input *input, struct xkb_state *state,
	const struct symbols *symbols);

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

// the pointer moved onto the selector or off it
void input_hover_session(struct input *input, bool on);

// the pointer moved onto a menu row, which takes the highlight
void input_hover_menu(struct input *input, size_t index);

// the pointer moved onto an avatar, or off them with INPUT_HOVER_NONE
void input_hover_user(struct input *input, int index);

// the pointer moved onto a power button, or off them with INPUT_HOVER_NONE
void input_hover_power(struct input *input, int button);

void input_press_power(struct input *input, size_t button);

bool input_place(struct input *input, bool users, bool power);

#endif
