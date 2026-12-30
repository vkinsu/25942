#define _POSIX_C_SOURCE 200112L
#define _POSIX_PTHREAD_SEMANTICS 1
#include <sys/types.h>
#include <unistd.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <inttypes.h>
#include <errno.h>
#include <string.h>

int main(void)
{
    sigset_t set;
    struct sigaction action;
    uintmax_t count = 0;
    int sig, error;
    sigemptyset(&set);
    sigaddset(&set, SIGINT);
    sigaddset(&set, SIGQUIT);
    if (sigprocmask(SIG_BLOCK, &set, NULL) == -1) {
        perror("sigprocmask"); return EXIT_FAILURE;
    }
    /* A background launch can inherit SIG_IGN from the invoking shell. */
    memset(&action, 0, sizeof action);
    action.sa_handler = SIG_DFL;
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGINT, &action, NULL) == -1 ||
        sigaction(SIGQUIT, &action, NULL) == -1) {
        perror("sigaction"); return EXIT_FAILURE;
    }
    printf("PID=%jd. Ctrl-C: bell. Ctrl-\\: count and exit.\n", (intmax_t)getpid());
    if (fflush(stdout) == EOF) { perror("stdout"); return EXIT_FAILURE; }
    for (;;) {
        error = sigwait(&set, &sig);
        if (error != 0) {
            fprintf(stderr, "sigwait: %s\n", strerror(error));
            return EXIT_FAILURE;
        }
        if (sig == SIGQUIT) break;
        if (sig == SIGINT) {
            ssize_t n;
            do { n = write(STDOUT_FILENO, "\a", 1); } while (n == -1 && errno == EINTR);
            if (n != 1) { perror("write bell"); return EXIT_FAILURE; }
            if (count == UINTMAX_MAX) {
                fputs("Counter overflow.\n", stderr); return EXIT_FAILURE;
            }
            ++count;
        }
    }
    printf("\nBell count: %ju\n", count);
    return fflush(stdout) == EOF ? EXIT_FAILURE : EXIT_SUCCESS;
}
