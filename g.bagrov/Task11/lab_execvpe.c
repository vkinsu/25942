#define _POSIX_C_SOURCE 200809L
#include <unistd.h>
#include <errno.h>
#include "lab_execvpe.h"

extern char **environ;

/*
 * Task 11: educational execvpe implementation using environ and execvp.
 * PATH is taken from envp, because execvp sees that temporary environment.
 * Only for single-threaded programs without signal handlers using environ.
 * Success replaces the process; failure restores environ and execvp's errno.
 */
int lab_execvpe(const char *file, char *const argv[], char *const envp[])
{
    char **saved_environ = environ;
    int saved_errno;

    environ = (char **)envp;
    execvp(file, argv);
    saved_errno = errno;
    environ = saved_environ;
    errno = saved_errno;
    return -1;
}
