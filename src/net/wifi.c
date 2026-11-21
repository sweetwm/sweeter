#include "net/wifi.h"

#include <dirent.h>
#include <linux/netlink.h>
#include <linux/rtnetlink.h>
#include <net/if.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "fs/file.h"
#include "log.h"
#include "netlink.h"

enum {
	// docker and libvirt bring dozens of links, few of them wireless
	LINKS_MAX = 64,
	WIRELESS_MAX = 8,
	PROC_FILE_SIZE = 4096,
	OPERSTATE_SIZE = 32,
};

static bool is_space(char c) {
	return c == ' ' || c == '\t';
}

static bool line_quality(
	const char *line, size_t length, const char *name, int32_t *quality) {
	size_t at = 0;
	while (at < length && is_space(line[at])) {
		at++;
	}
	size_t name_length = strlen(name);
	if (length - at <= name_length || line[at + name_length] != ':' ||
		memcmp(line + at, name, name_length) != 0) {
		return false;
	}
	at += name_length + 1;
	while (at < length && is_space(line[at])) {
		at++;
	}
	// the status word in hex
	while (at < length && !is_space(line[at])) {
		at++;
	}
	while (at < length && is_space(line[at])) {
		at++;
	}
	int32_t value = 0;
	size_t digits = 0;
	for (; at < length && line[at] >= '0' && line[at] <= '9'; at++) {
		if (++digits > 4) {
			return false;
		}
		value = value * 10 + (line[at] - '0');
	}
	if (digits == 0) {
		return false;
	}
	*quality = value < WIFI_QUALITY_MAX ? value : WIFI_QUALITY_MAX;
	return true;
}

bool wifi_quality(
	const char *data, size_t length, const char *name, int32_t *quality) {
	size_t at = 0;
	while (at < length) {
		const char *end = memchr(data + at, '\n', length - at);
		size_t line = end ? (size_t)(end - data) - at : length - at;
		if (line_quality(data + at, line, name, quality)) {
			return true;
		}
		at += line + 1;
	}
	return false;
}

// -65 and -80 dBm
int32_t wifi_bars(int32_t quality) {
	if (quality >= 45) {
		return 3;
	}
	return quality >= 30 ? 2 : 1;
}

// a truncated message still names its type
bool wifi_link_message(const char *data, size_t length) {
	size_t at = 0;
	while (length - at >= sizeof(struct nlmsghdr)) {
		struct nlmsghdr header;
		memcpy(&header, data + at, sizeof header);
		if (header.nlmsg_type == RTM_NEWLINK ||
			header.nlmsg_type == RTM_DELLINK) {
			return true;
		}
		size_t size = ((size_t)header.nlmsg_len + 3) & ~(size_t)3;
		if (header.nlmsg_len < sizeof header || size > length - at) {
			return false;
		}
		at += size;
	}
	return false;
}

// one interface's arcs, 0 while it is not up
static int32_t link_bars(const char *root, const char *name, const char *proc,
	size_t proc_length) {
	char path[512];
	char state[OPERSTATE_SIZE];
	char error[8];
	size_t length = 0;
	int written =
		snprintf(path, sizeof path, "%s/%s/operstate", root, name);
	if (written <= 0 || (size_t)written >= sizeof path ||
		file_read_small(path, state, sizeof state, &length, error,
			sizeof error) != FILE_OK ||
		length < 2 || memcmp(state, "up", 2) != 0 ||
		(length > 2 && state[2] != '\n')) {
		return 0;
	}
	// up without a line, as an access point is: show it full
	int32_t quality = WIFI_QUALITY_MAX;
	wifi_quality(proc, proc_length, name, &quality);
	return wifi_bars(quality);
}

static bool wireless(const char *root, const char *name) {
	char path[512];
	struct stat info;
	int written = snprintf(path, sizeof path, "%s/%s/wireless", root, name);
	return written > 0 && (size_t)written < sizeof path &&
	       stat(path, &info) == 0 && S_ISDIR(info.st_mode);
}

bool wifi_read(const char *root, const char *proc, struct wifi *wifi) {
	char data[PROC_FILE_SIZE];
	char error[8];
	size_t proc_length = 0;
	if (file_read_small(proc, data, sizeof data, &proc_length, error,
		    sizeof error) != FILE_OK) {
		proc_length = 0;
	}
	struct wifi now = {0};
	DIR *dir = opendir(root);
	size_t seen = 0;
	for (struct dirent *entry = dir ? readdir(dir) : NULL;
		entry && seen < LINKS_MAX && now.count < WIRELESS_MAX;
		entry = readdir(dir)) {
		const char *name = entry->d_name;
		if (name[0] == '.' ||
			strnlen(name, IF_NAMESIZE) >= IF_NAMESIZE) {
			continue;
		}
		seen++;
		if (wireless(root, name)) {
			now.count++;
			int32_t bars = link_bars(root, name, data, proc_length);
			now.bars = bars > now.bars ? bars : now.bars;
		}
	}
	if (dir) {
		closedir(dir);
	}
	bool changed = now.count != wifi->count || now.bars != wifi->bars;
	*wifi = now;
	return changed;
}

static void log_link(const struct wifi *wifi) {
	if (wifi->count == 0) {
		log_info("no Wi-Fi shows");
	} else if (wifi->bars == 0) {
		log_info("Wi-Fi is not connected");
	} else {
		log_info("Wi-Fi is connected, %d of %d arcs", (int)wifi->bars,
			WIFI_BARS);
	}
}

void wifi_watch(struct wifi *wifi, int *fd) {
	wifi_read(WIFI_NET_ROOT, WIFI_PROC, wifi);
	if (wifi->count == 0) {
		return;
	}
	log_link(wifi);
	*fd = netlink_open(NETLINK_ROUTE, RTMGRP_LINK);
	if (*fd < 0) {
		log_warn("failed to watch the network links: %m; Wi-Fi "
			 "updates once a minute");
	}
}

bool wifi_update(struct wifi *wifi) {
	struct wifi was = *wifi;
	if (!wifi_read(WIFI_NET_ROOT, WIFI_PROC, wifi)) {
		return false;
	}
	// the strength alone changes often, so it logs only for debugging
	if (was.count != wifi->count || (was.bars == 0) != (wifi->bars == 0)) {
		log_link(wifi);
	} else {
		log_debug("Wi-Fi shows %d of %d arcs", (int)wifi->bars,
			WIFI_BARS);
	}
	return true;
}

bool wifi_event(struct wifi *wifi, int *fd) {
	enum netlink_result result = netlink_read(*fd, wifi_link_message);
	if (result == NETLINK_READ_FAILED) {
		log_warn("lost the network link events: %m; Wi-Fi updates "
			 "once a minute");
		close(*fd);
		*fd = -1;
		return false;
	}
	return result == NETLINK_READ_CHANGED && wifi_update(wifi);
}
