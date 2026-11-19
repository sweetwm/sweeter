#ifndef SWEETGREET_GREETD_SOCKET_H
#define SWEETGREET_GREETD_SOCKET_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "greetd/reply.h"
#include "greetd/request.h"

enum greetd_read {
	GREETD_READ_AGAIN,
	GREETD_READ_DONE,
	GREETD_READ_LOST,
	// a length past GREETD_REPLY_MAX, the stream cannot be trusted after it
	GREETD_READ_BAD,
};

struct greetd_socket {
	// -1 without greetd
	int fd;
	// mlocked, since an answer is encoded into it; wiped once sent
	struct greetd_frame *out;
	size_t sent;
	char in[sizeof(uint32_t) + GREETD_REPLY_MAX];
	size_t received;
};

// a non-blocking stream connection to path, logged on failure
bool greetd_socket_open(struct greetd_socket *socket, const char *path);

// wipes what was not sent; accepts a socket that never opened
void greetd_socket_close(struct greetd_socket *socket);

// writes out as far as the socket takes it; false when the socket is gone
bool greetd_socket_send(struct greetd_socket *socket);

// part of out is still waiting for POLLOUT
bool greetd_socket_pending(const struct greetd_socket *socket);

// the payload points into in and lives until the next read
enum greetd_read greetd_socket_read(
	struct greetd_socket *socket, const char **payload, size_t *length);

#endif
