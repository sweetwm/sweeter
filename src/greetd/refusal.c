#include "greetd/refusal.h"

#include <string.h>

// greetd 0.10.3 words
static const struct {
	const char *code;
	const char *words;
} refusals[] = {
	{"MAXTRIES", "Too many attempts"},
	{"ACCT_EXPIRED", "Account expired"},
	{"NEW_AUTHTOK_REQD", "Password expired"},
	{"PERM_DENIED", "Access denied"},
};

const char *greetd_refusal(const char *text, size_t length, const char *wrong) {
	size_t start = length;
	while (start >= 2 && memcmp(text + start - 2, ": ", 2) != 0) {
		start--;
	}
	const char *code = start >= 2 ? text + start : text;
	size_t code_length = length - (size_t)(code - text);
	if (code_length == strlen("AUTH_ERR") &&
		memcmp(code, "AUTH_ERR", code_length) == 0) {
		return wrong;
	}
	for (size_t i = 0; i < sizeof refusals / sizeof refusals[0]; i++) {
		if (code_length == strlen(refusals[i].code) &&
			memcmp(code, refusals[i].code, code_length) == 0) {
			return refusals[i].words;
		}
	}
	return "Login failed";
}
