#ifndef SWEETGREET_APP_SIGNALS_H
#define SWEETGREET_APP_SIGNALS_H

#include <stdbool.h>

// the signals app_protect blocked, as a signalfd for poll
bool signals_open(int *fd);

// false when a signal asks the greeter to exit, child is set when a child
// exited
bool signals_read(int fd, bool *child);

#endif
