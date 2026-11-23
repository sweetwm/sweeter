#include "netlink.h"

#include <errno.h>
#include <linux/netlink.h>
#include <sys/socket.h>
#include <unistd.h>

// a uevent is 2 KiB of variables after its header, a link message less
enum { NETLINK_MESSAGE_MAX = 8192 };

int netlink_open(int protocol, uint32_t groups) {
	int fd = socket(AF_NETLINK, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC,
		protocol);
	if (fd < 0) {
		return -1;
	}
	struct sockaddr_nl address = {
		.nl_family = AF_NETLINK,
		.nl_groups = groups,
	};
	if (bind(fd, (struct sockaddr *)&address, sizeof address) != 0) {
		int error = errno;
		close(fd);
		errno = error;
		return -1;
	}
	return fd;
}

// only the kernel's messages count, anyone else's could be forged
enum netlink_result netlink_read(
	int fd, bool (*wanted)(const char *data, size_t length)) {
	enum netlink_result result = NETLINK_READ_QUIET;
	for (;;) {
		char message[NETLINK_MESSAGE_MAX];
		struct sockaddr_nl sender = {0};
		socklen_t size = sizeof sender;
		ssize_t length = recvfrom(fd, message, sizeof message, 0,
			(struct sockaddr *)&sender, &size);
		if (length < 0) {
			if (errno == EINTR) {
				continue;
			}
			if (errno == EAGAIN || errno == EWOULDBLOCK) {
				return result;
			}
			// an overflowed queue lost messages, so read again
			if (errno == ENOBUFS) {
				result = NETLINK_READ_CHANGED;
				continue;
			}
			return NETLINK_READ_FAILED;
		}
		if (size == sizeof sender && sender.nl_pid == 0 &&
			(!wanted || wanted(message, (size_t)length))) {
			result = NETLINK_READ_CHANGED;
		}
	}
}
