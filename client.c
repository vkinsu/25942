/* Shared client for task 31 and task 32. Input is stdin, not an argv string. */
#include "common.h"

#ifndef SHUT_WR
#define SHUT_WR 1  /* Historical shutdown(2) value for the write side. */
#endif

int main(int argc, char **argv)
{
    const char *path;
    struct sockaddr_un address;
    unsigned char buffer[IO_BLOCK];
    int fd, status = EXIT_SUCCESS;
    if (argc != 2) {
        fprintf(stderr, "Usage: %s socket-path\n", argv[0]);
        return EXIT_FAILURE;
    }
    path = argv[1];
    if (ignore_sigpipe() < 0 || make_address(path, &address) < 0) {
        perror("initialize client");
        return EXIT_FAILURE;
    }
    fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) { perror("socket"); return EXIT_FAILURE; }
    if (connect(fd, (struct sockaddr *)&address, sizeof address) < 0) {
        perror("connect");
        close(fd);
        return EXIT_FAILURE;
    }
    for (;;) {
        ssize_t n = read(STDIN_FILENO, buffer, sizeof buffer);
        if (n < 0) {
            if (errno == EINTR) continue;
            perror("read stdin"); status = EXIT_FAILURE; break;
        }
        if (n == 0) break;
        if (write_all(fd, buffer, (size_t)n) < 0) {
            perror("send text"); status = EXIT_FAILURE; break;
        }
    }
    if (shutdown(fd, SHUT_WR) < 0) {
        perror("shutdown"); status = EXIT_FAILURE;
    }
    if (close(fd) < 0) { perror("close"); status = EXIT_FAILURE; }
    return status;
}
