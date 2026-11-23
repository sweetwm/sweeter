#ifndef SWEETER_NETLINK_H
#define SWEETER_NETLINK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// a kernel netlink stream, non-blocking, -1 and errno when it fails
int netlink_open(int protocol, uint32_t groups);

enum netlink_result {
	NETLINK_READ_QUIET,
	// a wanted message came, or messages were lost
	NETLINK_READ_CHANGED,
	NETLINK_READ_FAILED,
};

// reads every waiting message; a NULL wanted takes every kernel message
enum netlink_result netlink_read(
	int fd, bool (*wanted)(const char *data, size_t length));

#endif
