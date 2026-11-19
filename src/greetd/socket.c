#include "greetd/socket.h"

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "log.h"

enum { HEADER_SIZE = sizeof(uint32_t) };

static struct greetd_frame *frame_create(void) {
	struct greetd_frame *frame = mmap(NULL, sizeof *frame,
		PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (frame == MAP_FAILED) {
		log_error("failed to allocate the greetd send buffer: %m");
		return NULL;
	}
	if (mlock(frame, sizeof *frame) != 0) {
		log_warn("failed to lock the greetd send buffer in memory: %m");
	}
	return frame;
}

// the connect may wait for greetd to accept; the loop only ever sees the
// socket non-blocking
static int connect_to(const char *path) {
	struct sockaddr_un address = {.sun_family = AF_UNIX};
	size_t length = strlen(path);
	if (length == 0 || length >= sizeof address.sun_path) {
		errno = ENAMETOOLONG;
		return -1;
	}
	memcpy(address.sun_path, path, length);
	int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
	if (fd < 0) {
		return -1;
	}
	if (connect(fd, (const struct sockaddr *)&address, sizeof address) !=
			0 ||
		fcntl(fd, F_SETFL, O_NONBLOCK) != 0) {
		int error = errno;
		close(fd);
		errno = error;
		return -1;
	}
	return fd;
}

bool greetd_socket_open(struct greetd_socket *socket, const char *path) {
	*socket = (struct greetd_socket){.fd = -1};
	socket->out = frame_create();
	if (!socket->out) {
		return false;
	}
	socket->fd = connect_to(path);
	if (socket->fd < 0) {
		log_error("failed to connect to greetd at %s: %m", path);
		greetd_socket_close(socket);
		return false;
	}
	return true;
}

void greetd_socket_close(struct greetd_socket *socket) {
	if (socket->fd >= 0) {
		close(socket->fd);
	}
	if (socket->out) {
		explicit_bzero(socket->out, sizeof *socket->out);
		munmap(socket->out, sizeof *socket->out);
	}
	*socket = (struct greetd_socket){.fd = -1};
}

bool greetd_socket_pending(const struct greetd_socket *socket) {
	return socket->out && socket->sent < socket->out->length;
}

bool greetd_socket_send(struct greetd_socket *socket) {
	struct greetd_frame *out = socket->out;
	while (socket->sent < out->length) {
		ssize_t n = write(socket->fd, out->bytes + socket->sent,
			out->length - socket->sent);
		if (n < 0 && errno == EINTR) {
			continue;
		}
		if (n < 0 && errno == EAGAIN) {
			return true;
		}
		if (n <= 0) {
			return false;
		}
		socket->sent += (size_t)n;
	}
	explicit_bzero(out->bytes, out->length);
	out->length = 0;
	socket->sent = 0;
	return true;
}

// reads no further than the frame, so a reply never runs into the next
static size_t wanted(const struct greetd_socket *socket, bool *bad) {
	if (socket->received < HEADER_SIZE) {
		return HEADER_SIZE;
	}
	uint32_t length = 0;
	memcpy(&length, socket->in, HEADER_SIZE);
	*bad = length > GREETD_REPLY_MAX;
	return HEADER_SIZE + (*bad ? 0 : length);
}

enum greetd_read greetd_socket_read(
	struct greetd_socket *socket, const char **payload, size_t *length) {
	for (;;) {
		bool bad = false;
		size_t want = wanted(socket, &bad);
		if (bad) {
			return GREETD_READ_BAD;
		}
		if (socket->received == want) {
			*payload = socket->in + HEADER_SIZE;
			*length = want - HEADER_SIZE;
			socket->received = 0;
			return GREETD_READ_DONE;
		}
		ssize_t n = read(socket->fd, socket->in + socket->received,
			want - socket->received);
		if (n < 0 && errno == EINTR) {
			continue;
		}
		if (n < 0 && errno == EAGAIN) {
			return GREETD_READ_AGAIN;
		}
		if (n <= 0) {
			return GREETD_READ_LOST;
		}
		socket->received += (size_t)n;
	}
}
