#include "input/secret.h"

#include <string.h>
#include <sys/mman.h>

#include "log.h"

struct secret *secret_create(void) {
	struct secret *secret = mmap(NULL, sizeof *secret,
		PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (secret == MAP_FAILED) {
		log_error("failed to allocate the secret buffer: %m");
		return NULL;
	}
	// typing still works without it; the secret could reach swap
	if (mlock(secret, sizeof *secret) != 0) {
		log_warn("failed to lock the secret buffer in memory: %m");
	}
	return secret;
}

void secret_destroy(struct secret *secret) {
	if (!secret) {
		return;
	}
	explicit_bzero(secret, sizeof *secret);
	munmap(secret, sizeof *secret);
}

bool secret_append(struct secret *secret, const char *text, size_t length) {
	if (length > SECRET_MAX - secret->length) {
		return false;
	}
	memcpy(secret->bytes + secret->length, text, length);
	secret->length += length;
	secret->bytes[secret->length] = '\0';
	return true;
}

static bool is_continuation(char byte) {
	return ((unsigned char)byte & 0xc0) == 0x80;
}

bool secret_backspace(struct secret *secret) {
	if (secret->length == 0) {
		return false;
	}
	size_t end = secret->length - 1;
	while (end > 0 && is_continuation(secret->bytes[end])) {
		end--;
	}
	explicit_bzero(secret->bytes + end, secret->length - end);
	secret->length = end;
	return true;
}

void secret_clear(struct secret *secret) {
	explicit_bzero(secret->bytes, sizeof secret->bytes);
	secret->length = 0;
}
