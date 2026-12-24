#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/select.h>
#include <ctype.h>
#include <string.h>

#define SOCK_PATH "./task31.sock"
#define BUF_SIZE 1024
#define MAX_CLIENTS 10

void to_uppercase_array(char *arr, size_t len) {
    for (size_t i = 0; i < len; i++) {
        arr[i] = (char)toupper((unsigned char)arr[i]);
    }
}

int main() {
    int listen_fd, max_fd;
    struct sockaddr_un addr;
    char buffer[BUF_SIZE];
    ssize_t bytes_read;
    
    int client_fds[MAX_CLIENTS];
    for (int i = 0; i < MAX_CLIENTS; i++) {
        client_fds[i] = -1;
    }

    unlink(SOCK_PATH);

    // socket
    listen_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (listen_fd < 0) {
        perror("socket");
        exit(1);
    }

    // address
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCK_PATH, sizeof(addr.sun_path) - 1);

    // binding
    if (bind(listen_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind");
        exit(1);
    }

    if (listen(listen_fd, MAX_CLIENTS) < 0) {
        perror("listen");
        exit(1);
    }

    printf("Server started. Waiting for connections...\n");

    while (1) {
        fd_set read_fds;
        FD_ZERO(&read_fds);
        FD_SET(listen_fd, &read_fds);
        max_fd = listen_fd;

        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (client_fds[i] != -1) {
                FD_SET(client_fds[i], &read_fds);
                if (client_fds[i] > max_fd) max_fd = client_fds[i];
            }
        }

        int activity = select(max_fd + 1, &read_fds, NULL, NULL, NULL);
        if (activity < 0) { perror("select"); break; }

        if (FD_ISSET(listen_fd, &read_fds)) {
            int conn_fd = accept(listen_fd, NULL, NULL);
            if (conn_fd >= 0) {
                int added = 0;
                for (int i = 0; i < MAX_CLIENTS; i++) {
                    if (client_fds[i] == -1) {
                        client_fds[i] = conn_fd;
                        printf("New client connected (fd: %d)\n", conn_fd);
                        added = 1;
                        break;
                    }
                }
                if (!added) close(conn_fd);
            }
        }

        for (int i = 0; i < MAX_CLIENTS; i++) {
            int fd = client_fds[i];
            if (fd != -1 && FD_ISSET(fd, &read_fds)) {
                bytes_read = read(fd, buffer, BUF_SIZE);
                if (bytes_read > 0) {
                    to_uppercase_array(buffer, bytes_read);
                    write(STDOUT_FILENO, buffer, bytes_read);
                } else {
                    printf("Client (fd: %d) disconnected\n", fd);
                    close(fd);
                    client_fds[i] = -1;
                }
            }
        }
    }

    close(listen_fd);
    unlink(SOCK_PATH);
    return 0;
}
