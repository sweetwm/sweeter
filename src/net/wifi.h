#ifndef SWEETER_NET_WIFI_H
#define SWEETER_NET_WIFI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define WIFI_NET_ROOT "/sys/class/net"
#define WIFI_PROC "/proc/net/wireless"

enum {
	WIFI_BARS = 3,
	WIFI_QUALITY_MAX = 70,
};

// what the status pill shows
struct wifi {
	// the wireless interfaces, none hides the icon
	size_t count;
	// arcs lit for the strongest connected one, 0 while none is
	int32_t bars;
};

bool wifi_quality(
	const char *data, size_t length, const char *name, int32_t *quality);

int32_t wifi_bars(int32_t quality);

// an rtnetlink message about a link
bool wifi_link_message(const char *data, size_t length);

bool wifi_read(const char *root, const char *proc, struct wifi *wifi);

void wifi_watch(struct wifi *wifi, int *fd);

// on the minute tick, as the quality sends no event; true when it changed
bool wifi_update(struct wifi *wifi);

bool wifi_event(struct wifi *wifi, int *fd);

#endif
