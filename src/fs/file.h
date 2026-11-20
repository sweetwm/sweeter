#ifndef SWEETGREET_FS_FILE_H
#define SWEETGREET_FS_FILE_H

#include <stdbool.h>
#include <stddef.h>
#include <sys/stat.h>

enum file_result {
	FILE_OK,
	FILE_MISSING,
	FILE_FAILED,
};

// opened, a regular file of at most max bytes; close *fd
enum file_result file_open(const char *path, size_t max, int *fd,
	struct stat *info, char *error, size_t error_size);

// all of a file from file_open, checked against the size it had then
enum file_result file_read_open(int fd, const struct stat *info, char **data,
	size_t *length, char *error, size_t error_size);

// a regular file of at most max bytes, NUL-terminated; free *data
enum file_result file_read(const char *path, size_t max, char **data,
	size_t *length, char *error, size_t error_size);

enum file_result file_read_small(const char *path, char *buffer, size_t size,
	size_t *length, char *error, size_t error_size);

// every byte, through short writes and EINTR; errno tells why not
bool file_write_all(int fd, const void *data, size_t length);

// an absolute path, or a bare name on PATH, that is executable
bool file_program_found(const char *program);

#endif
