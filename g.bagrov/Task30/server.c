#define _POSIX_C_SOURCE 200112L
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <ctype.h>

static int output_all(const char *p, size_t n)
{
    while (n) {
        ssize_t sent = write(STDOUT_FILENO, p, n);
        if (sent < 0) { if (errno == EINTR) continue; return -1; }
        if (sent == 0) { errno = EIO; return -1; }
        p += sent; n -= (size_t)sent;
    }
    return 0;
}

int main(int argc, char **argv)
{
    struct sockaddr_un addr;
    int listener = -1, client = -1, bound = 0, result = EXIT_FAILURE;
    char buffer[4096];
    if (argc != 2) { fprintf(stderr, "Usage: %s socket_path\n", argv[0]); return result; }
    memset(&addr, 0, sizeof addr);
    addr.sun_family = AF_UNIX;
    if (strlen(argv[1]) >= sizeof addr.sun_path) {
        fputs("Socket path is too long.\n", stderr); return result;
    }
    strcpy(addr.sun_path, argv[1]);
    listener = socket(AF_UNIX, SOCK_STREAM, 0);
    if (listener == -1) { perror("socket"); goto cleanup; }
    /* Never unlink an existing path: it may belong to another server. */
    if (bind(listener, (struct sockaddr *)&addr, sizeof addr) == -1) {
        perror("bind (choose a new socket path)"); goto cleanup;
    }
    bound = 1;
    if (listen(listener, 1) == -1) { perror("listen"); goto cleanup; }
    fprintf(stderr, "Listening: %s\n", argv[1]);
    do { client = accept(listener, NULL, NULL); } while (client == -1 && errno == EINTR);
    if (client == -1) { perror("accept"); goto cleanup; }
    for (;;) {
        ssize_t n = read(client, buffer, sizeof buffer);
        size_t i;
        if (n == 0) break;
        if (n < 0) { if (errno == EINTR) continue; perror("read"); goto cleanup; }
        for (i = 0; i < (size_t)n; ++i) buffer[i] = (char)toupper((unsigned char)buffer[i]);
        if (output_all(buffer, (size_t)n) == -1) { perror("stdout"); goto cleanup; }
    }
    result = EXIT_SUCCESS;
cleanup:
    if (client != -1 && close(client) == -1) { perror("close client"); result = EXIT_FAILURE; }
    if (listener != -1 && close(listener) == -1) { perror("close listener"); result = EXIT_FAILURE; }
    if (bound && unlink(argv[1]) == -1) { perror("unlink socket"); result = EXIT_FAILURE; }
    return result;
}
