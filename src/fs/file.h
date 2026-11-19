#ifndef SWEETGREET_FS_FILE_H
#define SWEETGREET_FS_FILE_H

#include <stddef.h>

enum file_result {
	FILE_OK,
	FILE_MISSING,
	FILE_FAILED,
};

// a regular file of at most max bytes, NUL-terminated; free *data
enum file_result file_read(const char *path, size_t max, char **data,
	size_t *length, char *error, size_t error_size);

#endif
