/* Task 32: signal-driven socket I/O, using SVR4-era signal interfaces. */
#include "common.h"
#ifdef __sun
#include <sys/file.h>
#endif

#if defined(SIGIO)
#define IO_SIGNAL SIGIO
#elif defined(SIGPOLL)
#define IO_SIGNAL SIGPOLL
#else
#error "SIGIO or SIGPOLL is required"
#endif

#if defined(__sun) && defined(FASYNC)
#define ASYNC_FLAG FASYNC
#elif defined(O_ASYNC)
#define ASYNC_FLAG O_ASYNC
#elif defined(FASYNC)
#define ASYNC_FLAG FASYNC
#endif

#if defined(IPC_USE_IOCTL) || !defined(F_SETOWN) || !defined(ASYNC_FLAG)
#include <sys/ioctl.h>
#ifdef __sun
#include <sys/filio.h>
#include <sys/sockio.h>
#endif
#endif

static volatile sig_atomic_t stopping = 0;

static void on_signal(int number)
{
    if (number == SIGINT || number == SIGTERM)
        stopping = 1;
}

static int enable_async(int fd)
{
#if !defined(IPC_USE_IOCTL) && defined(F_SETOWN) && defined(ASYNC_FLAG)
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1 || fcntl(fd, F_SETOWN, (int)getpid()) == -1)
        return -1;
    return fcntl(fd, F_SETFL, flags | O_NONBLOCK | ASYNC_FLAG);
#elif defined(SIOCSPGRP) && defined(FIOASYNC)
    int owner = (int)getpid();
    int enabled = 1;
    if (ioctl(fd, SIOCSPGRP, &owner) == -1)
        return -1;
    return ioctl(fd, FIOASYNC, &enabled);
#else
#error "Sockets need F_SETOWN with FASYNC/O_ASYNC, or SIOCSPGRP with FIOASYNC"
#endif
}

int main(int argc, char **argv)
{
    const char *path = argc == 2 ? argv[1] : "/tmp/task32.sock";
    int clients[MAX_CLIENTS], listener, i, status = EXIT_SUCCESS;
    sigset_t signals, wait_mask;
    struct sigaction action;
    if (argc > 2) {
        fprintf(stderr, "Usage: %s [socket-path]\n", argv[0]);
        return EXIT_FAILURE;
    }
    for (i = 0; i < MAX_CLIENTS; ++i) clients[i] = -1;
    sigemptyset(&signals);
    sigaddset(&signals, IO_SIGNAL);
    sigaddset(&signals, SIGINT);
    sigaddset(&signals, SIGTERM);
    /* Keep notifications queued while scanning sockets. */
    memset(&action, 0, sizeof action);
    action.sa_handler = on_signal;
    sigemptyset(&action.sa_mask);
    if (sigprocmask(SIG_BLOCK, &signals, &wait_mask) < 0 ||
        sigaction(IO_SIGNAL, &action, NULL) < 0 ||
        sigaction(SIGINT, &action, NULL) < 0 ||
        sigaction(SIGTERM, &action, NULL) < 0 || ignore_sigpipe() < 0) {
        perror("signals");
        return EXIT_FAILURE;
    }
    sigdelset(&wait_mask, IO_SIGNAL);
    sigdelset(&wait_mask, SIGINT);
    sigdelset(&wait_mask, SIGTERM);
    listener = create_listener(path);
    if (listener < 0) { perror("create listener"); return EXIT_FAILURE; }
    if (enable_async(listener) < 0) {
        perror("enable SIGIO"); close(listener); unlink(path);
        return EXIT_FAILURE;
    }
    fprintf(stderr, "Task 32: SIGIO server on %s; stop with Ctrl+C.\n", path);
    while (!stopping) {
        int progress = 0, number;
        sigset_t pending;

        /* A busy socket must not postpone shutdown indefinitely. */
        if (sigpending(&pending) < 0) {
            perror("sigpending");
            status = EXIT_FAILURE;
            break;
        }
        if (sigismember(&pending, SIGINT) || sigismember(&pending, SIGTERM))
            break;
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
        if (progress) continue; /* More data may exist without another signal. */
        /* Atomically unblock notifications and sleep after finding no input. */
        if (sigsuspend(&wait_mask) == -1 && errno != EINTR) {
            perror("sigsuspend");
            status = EXIT_FAILURE;
            break;
        }
    }
    close_clients(clients);
    close(listener);
    if (unlink(path) < 0) { perror("unlink socket"); status = EXIT_FAILURE; }
    return status;
}
