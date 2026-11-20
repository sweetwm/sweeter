#ifndef SWEETGREET_INPUT_INTERNAL_H
#define SWEETGREET_INPUT_INTERNAL_H

#include <stdbool.h>

#include "input/input.h"
#include "input/key.h"

// wipes what the field holds and stops a repeat
void input_clear(struct input *input);

void input_open_menu(struct input *input);

bool input_focus_key(struct input *input, enum key_action action, bool repeat,
	bool *repeats);

#endif
