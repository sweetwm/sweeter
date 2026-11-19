#ifndef SWEETGREET_UTF8_H
#define SWEETGREET_UTF8_H

#include <stdbool.h>
#include <stddef.h>

// valid UTF-8 without control characters or bidi overrides
bool utf8_is_plain(const char *text, size_t length);

// outside text as one plain line of at most max bytes, each bad character a
// space; returns its length, out is not terminated
size_t utf8_line(const char *text, size_t size, char *out, size_t max);

#endif
