#include "common.h"
#include <sys/file.h>
#include <time.h>

static int enable_async(int fd)
{
    int flags;
    if (fcntl(fd, F_SETOWN, getpid()) == -1) return -1;
    flags = fcntl(fd, F_GETFL);
    if (flags == -1) return -1;
#if defined(__sun)
    return fcntl(fd, F_SETFL, flags | O_NONBLOCK | FASYNC);
#elif defined(O_ASYNC)
    return fcntl(fd, F_SETFL, flags | O_NONBLOCK | O_ASYNC);
#else
#error "This platform needs an implementation of signal-driven socket I/O"
#endif
}

int main(int argc, char **argv)
{
    const char *path = argc == 2 ? argv[1] : "/tmp/task32.sock";
    int clients[MAX_CLIENTS], listener, i, status = EXIT_SUCCESS, stopping = 0;
    sigset_t signals;
    struct timespec no_wait = {0, 0};
    if (argc > 2) {
        fprintf(stderr, "Usage: %s [socket-path]\n", argv[0]);
        return EXIT_FAILURE;
    }
    for (i = 0; i < MAX_CLIENTS; ++i) clients[i] = -1;
    sigemptyset(&signals);
    sigaddset(&signals, SIGIO);
    sigaddset(&signals, SIGINT);
    sigaddset(&signals, SIGTERM);
    if (sigprocmask(SIG_BLOCK, &signals, NULL) < 0 || ignore_sigpipe() < 0) {
        perror("signals"); return EXIT_FAILURE;
    }
    listener = create_listener(path);
    if (listener < 0) { perror("create listener"); return EXIT_FAILURE; }
    if (enable_async(listener) < 0) {
        perror("enable SIGIO"); close(listener); unlink(path);
        return EXIT_FAILURE;
    }
    fprintf(stderr, "Task 32: SIGIO server on %s; stop with Ctrl+C.\n", path);
    while (!stopping) {
        int progress = 0, number;
        for (;;) {
            number = sigtimedwait(&signals, NULL, &no_wait);
            if (number == SIGINT || number == SIGTERM) stopping = 1;
            if (number < 0) {
                if (errno == EINTR) continue;
                if (errno != EAGAIN) {
                    perror("sigtimedwait"); status = EXIT_FAILURE; stopping = 1;
                }
                break;
            }
        }
        if (stopping) break;
        number = accept_clients(listener, clients, enable_async);
        if (number < 0) { perror("accept/configure"); status = EXIT_FAILURE; break; }
        if (number > 0) progress = 1;
        for (i = 0; i < MAX_CLIENTS; ++i) {
            int result;
            if (clients[i] == -1) continue;
            result = receive_upper(clients[i]);
            if (result == -2) {
                perror("write stdout"); status = EXIT_FAILURE; stopping = 1;
                break;
            }
            if (result == -1) {
                close(clients[i]); clients[i] = -1; progress = 1;
            } else if (result == 1) progress = 1;
        }
        if (stopping) break;
        if (progress) continue; 
        do { number = sigwaitinfo(&signals, NULL); }
        while (number < 0 && errno == EINTR);
        if (number < 0) { perror("sigwaitinfo"); status = EXIT_FAILURE; break; }
        if (number == SIGINT || number == SIGTERM) stopping = 1;
    }
    close_clients(clients);
    close(listener);
    if (unlink(path) < 0) { perror("unlink socket"); status = EXIT_FAILURE; }
    return status;
}
