/* Task 31: several AF_UNIX clients multiplexed with poll(). */
#include "common.h"
#if defined(__sun) || defined(IPC_USE_SYS_POLL_H)
#include <sys/poll.h>
#else
#include <poll.h>
#endif

static volatile sig_atomic_t stopping = 0;
static void stop_server(int number) { (void)number; stopping = 1; }

int main(int argc, char **argv)
{
    const char *path = argc == 2 ? argv[1] : "/tmp/task31.sock";
    int clients[MAX_CLIENTS], listener, i, status = EXIT_SUCCESS;
    struct pollfd watched[MAX_CLIENTS + 1];
    struct sigaction action;
    if (argc > 2) {
        fprintf(stderr, "Usage: %s [socket-path]\n", argv[0]);
        return EXIT_FAILURE;
    }
    for (i = 0; i < MAX_CLIENTS; ++i) clients[i] = -1;
    memset(&action, 0, sizeof action);
    action.sa_handler = stop_server;
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGINT, &action, NULL) < 0 ||
        sigaction(SIGTERM, &action, NULL) < 0 || ignore_sigpipe() < 0) {
        perror("signals"); return EXIT_FAILURE;
    }
    listener = create_listener(path);
    if (listener < 0) { perror("create listener"); return EXIT_FAILURE; }
    fprintf(stderr, "Task 31: listening on %s; stop with Ctrl+C.\n", path);
    while (!stopping) {
        int ready;
        watched[0].fd = listener;
        watched[0].events = POLLIN;
        watched[0].revents = 0;
        for (i = 0; i < MAX_CLIENTS; ++i) {
            watched[i + 1].fd = clients[i];
            watched[i + 1].events = POLLIN;
            watched[i + 1].revents = 0;
        }
        /* Timeout only bounds shutdown latency; ready input wakes immediately. */
        ready = poll(watched, MAX_CLIENTS + 1, 500);
        if (ready < 0) {
            if (errno == EINTR) continue;
            perror("poll"); status = EXIT_FAILURE; break;
        }
        if (stopping) break;
        if (watched[0].revents & (POLLERR | POLLHUP | POLLNVAL)) {
            fprintf(stderr, "Listening socket failed.\n");
            status = EXIT_FAILURE; break;
        }
        /* Process the snapshot before accepting clients into vacant slots. */
        for (i = 0; i < MAX_CLIENTS; ++i) {
            short events = watched[i + 1].revents;
            if (clients[i] != -1 && events & (POLLIN | POLLHUP | POLLERR)) {
                int result = receive_upper(clients[i]);
                if (result == -2) {
                    perror("write stdout"); status = EXIT_FAILURE; stopping = 1;
                    break;
                }
                if (result == -1) { close(clients[i]); clients[i] = -1; }
            }
        }
        if (!stopping && watched[0].revents & POLLIN) {
            if (accept_clients(listener, clients, NULL) < 0) {
                perror("accept"); status = EXIT_FAILURE; break;
            }
        }
    }
    close_clients(clients);
    close(listener);
    if (unlink(path) < 0) { perror("unlink socket"); status = EXIT_FAILURE; }
    return status;
}
