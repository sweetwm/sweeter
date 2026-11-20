#include "power/uevent.h"

#include <errno.h>
#include <linux/netlink.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

enum {
	// the kernel's uevent buffer is 2 KiB of variables after the header
	UEVENT_MESSAGE_MAX = 8192,
	// udev listens on group 2, group 1 is the kernel's own
	UEVENT_KERNEL_GROUP = 1,
};

const char *uevent_find(const char *data, size_t length, const char *key,
	size_t *value_length) {
	size_t key_length = strlen(key);
	size_t at = 0;
	while (at < length) {
		size_t end = at;
		while (end < length && data[end] != '\n' && data[end] != '\0') {
			end++;
		}
		if (end - at > key_length && data[at + key_length] == '=' &&
			memcmp(data + at, key, key_length) == 0) {
			*value_length = end - at - key_length - 1;
			return data + at + key_length + 1;
		}
		at = end + 1;
	}
	return NULL;
}

bool uevent_power_supply(const char *data, size_t length) {
	static const char subsystem[] = "power_supply";
	size_t size = 0;
	const char *value = uevent_find(data, length, "SUBSYSTEM", &size);
	return value && size == sizeof subsystem - 1 &&
	       memcmp(value, subsystem, size) == 0;
}

int uevent_open(void) {
	int fd = socket(AF_NETLINK, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC,
		NETLINK_KOBJECT_UEVENT);
	if (fd < 0) {
		return -1;
	}
	struct sockaddr_nl address = {
		.nl_family = AF_NETLINK,
		.nl_groups = UEVENT_KERNEL_GROUP,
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
enum uevent_result uevent_read(int fd) {
	enum uevent_result result = UEVENT_QUIET;
	for (;;) {
		char message[UEVENT_MESSAGE_MAX];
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
				result = UEVENT_POWER;
				continue;
			}
			return UEVENT_FAILED;
		}
		if (size == sizeof sender && sender.nl_pid == 0 &&
			uevent_power_supply(message, (size_t)length)) {
			result = UEVENT_POWER;
		}
	}
}
