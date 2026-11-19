#ifndef SWEETGREET_INPUT_INPUT_H
#define SWEETGREET_INPUT_INPUT_H

#include <stdbool.h>
#include <stdint.h>

struct conversation;
struct keyboard;
struct secret;
struct xkb_compose_table;
struct xkb_context;

struct input {
	struct conversation *conversation;
	struct xkb_context *xkb;
	struct xkb_compose_table *compose;
	bool compose_loaded;
	// what the field holds, the login or an answer
	struct secret *secret;
	int repeat_fd;
	struct keyboard *repeat_keyboard;
	uint32_t repeat_key;
};

bool input_init(struct input *input, struct conversation *conversation);

void input_finish(struct input *input);

void input_press(struct input *input, struct keyboard *keyboard, uint32_t key);

void input_release(
	struct input *input, const struct keyboard *keyboard, uint32_t key);

// stops a repeat from this keyboard: on leave, a new keymap or its destroy
void input_forget(struct input *input, const struct keyboard *keyboard);

// the repeat timer is readable
void input_repeat(struct input *input);

#endif
