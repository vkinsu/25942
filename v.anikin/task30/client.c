#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <string.h>

#define SOCK_PATH "./task30.sock"

int main(int argc, char *argv[]) {
    int fd;
    struct sockaddr_un addr;

    if (argc < 2) {
        fprintf(stderr, "How to use: %s ...message...\n", argv[0]);
        exit(1);
    }

    // socket
    fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) {
        perror("socket failed");
        exit(1);
    }

    // address
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCK_PATH, sizeof(addr.sun_path) - 1);

    // connect
    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("connect failed");
        exit(1);
    }

    for (int i = 1; i < argc; i++) {
        write(fd, argv[i], strlen(argv[i]));
        write(fd, " ", 1);
    }
    write(fd, "\n", 1);

    close(fd);

    return 0;
}
