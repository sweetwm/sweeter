#ifndef SWEETGREET_INPUT_INPUT_H
#define SWEETGREET_INPUT_INPUT_H

#include <stdbool.h>
#include <stdint.h>

struct conversation;
struct field;
struct keyboard;
struct secret;
struct xkb_compose_table;
struct xkb_context;
struct xkb_state;

struct input {
	struct conversation *conversation;
	const struct field *field;
	struct xkb_context *xkb;
	struct xkb_compose_table *compose;
	bool compose_loaded;
	// what the field holds, the login or an answer
	struct secret *secret;
	// a hidden answer shows as typed; off again after each answer
	bool revealed;
	bool caps_lock;
	// something the card shows changed; the loop takes it
	bool changed;
	int repeat_fd;
	struct keyboard *repeat_keyboard;
	uint32_t repeat_key;
};

bool input_init(struct input *input, struct conversation *conversation,
	const struct field *field);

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

#endif
