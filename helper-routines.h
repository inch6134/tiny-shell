#ifndef HELPER_ROUTINES_H
#define HELPER_ROUTINES_H

#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>

// Helper routine declarations
int parseline(const char *cmdline, char **argv);
void sigquit_handler(int sig);
void usage(void);
void unix_error(const char *msg);
void app_error(const char *msg);

typedef void handler_t(int);
handler_t *Signal(int signum, handler_t *handler);

#endif // HELPER_ROUTINES_H
