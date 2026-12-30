#define _POSIX_C_SOURCE 200112L
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

int main(int argc, char **argv)
{
    struct sockaddr_un addr;
    struct sigaction ignore;
    int fd, failed = 0;
    char buffer[4096];
    if (argc != 2) { fprintf(stderr, "Usage: %s socket_path < text_file\n", argv[0]); return EXIT_FAILURE; }
    memset(&addr, 0, sizeof addr);
    addr.sun_family = AF_UNIX;
    if (strlen(argv[1]) >= sizeof addr.sun_path) {
        fputs("Socket path is too long.\n", stderr); return EXIT_FAILURE;
    }
    strcpy(addr.sun_path, argv[1]);
    memset(&ignore, 0, sizeof ignore);
    ignore.sa_handler = SIG_IGN;
    sigemptyset(&ignore.sa_mask);
    if (sigaction(SIGPIPE, &ignore, NULL) == -1) { perror("sigaction"); return EXIT_FAILURE; }
    fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd == -1) { perror("socket"); return EXIT_FAILURE; }
    if (connect(fd, (struct sockaddr *)&addr, sizeof addr) == -1) {
        perror("connect"); close(fd); return EXIT_FAILURE;
    }
    for (;;) {
        ssize_t n = read(STDIN_FILENO, buffer, sizeof buffer);
        size_t offset = 0;
        if (n == 0) break;
        if (n < 0) { if (errno == EINTR) continue; perror("stdin"); failed = 1; break; }
        while (offset < (size_t)n) {
            ssize_t sent = write(fd, buffer + offset, (size_t)n - offset);
            if (sent < 0 && errno == EINTR) continue;
            if (sent <= 0) { if (sent == 0) errno = EIO; perror("socket write"); failed = 1; break; }
            offset += (size_t)sent;
        }
        if (failed) break;
    }
    if (close(fd) == -1) { perror("close"); failed = 1; }
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
