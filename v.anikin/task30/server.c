#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <ctype.h>
#include <string.h>

#define SOCK_PATH "./task30.sock"
#define BUF_SIZE 1024

void to_uppercase_array(char *arr, size_t len) {
    for (size_t i = 0; i < len; i++) {
        arr[i] = (char)toupper((unsigned char)arr[i]);
    }
}

int main() {
    int listen_fd, conn_fd;
    struct sockaddr_un addr;
    char buffer[BUF_SIZE]; 
    ssize_t bytes_read;

    unlink(SOCK_PATH);

    // socket
    listen_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (listen_fd < 0) {
        perror("socket failed");
        exit(1);
    }

    // address
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCK_PATH, sizeof(addr.sun_path) - 1);

    // binding
    if (bind(listen_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind failed");
        exit(1);
    }

    if (listen(listen_fd, 1) < 0) {
        perror("listen failed");
        exit(1);
    }

    // accept
    conn_fd = accept(listen_fd, NULL, NULL);
    if (conn_fd < 0) {
        perror("accept failed");
        exit(1);
    }

    // read
    while ((bytes_read = read(conn_fd, buffer, BUF_SIZE)) > 0) {
        to_uppercase_array(buffer, bytes_read);
        write(STDOUT_FILENO, buffer, bytes_read);
    }

    close(conn_fd);
    close(listen_fd);
    unlink(SOCK_PATH);

    return 0;
}
