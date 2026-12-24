#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <fcntl.h> 
#include <sys/file.h>
#include <signal.h>    
#include <ctype.h>
#include <string.h>
#include <errno.h>

#define SOCK_PATH "./task32.sock"
#define BUF_SIZE 1024
#define MAX_CLIENTS 10

volatile sig_atomic_t io_flag = 0; 

void to_uppercase_array(char *arr, size_t len) {
    for (size_t i = 0; i < len; i++) {
        arr[i] = (char)toupper((unsigned char)arr[i]);
    }
}

void sigio_handler(int signum) {
    (void)signum; 
    io_flag = 1;
}

int main(void) {
    int listen_fd;
    struct sockaddr_un addr;
    char buffer[BUF_SIZE];
    ssize_t bytes_read;
    
    int client_fds[MAX_CLIENTS];
    for (int i = 0; i < MAX_CLIENTS; i++) {
        client_fds[i] = -1;
    }

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = sigio_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    if (sigaction(SIGIO, &sa, NULL) < 0) {
        perror("sigaction");
        exit(1);
    }

    sigset_t block_mask, old_mask;
    sigemptyset(&block_mask);
    sigaddset(&block_mask, SIGIO);
    if (sigprocmask(SIG_BLOCK, &block_mask, &old_mask) < 0) {
        perror("sigprocmask");
        exit(1);
    }

    unlink(SOCK_PATH);

    listen_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (listen_fd < 0) { perror("socket"); exit(1); }

    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCK_PATH, sizeof(addr.sun_path) - 1);

    if (bind(listen_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind"); exit(1);
    }

    if (listen(listen_fd, MAX_CLIENTS) < 0) {
        perror("listen"); exit(1);
    }

    if (fcntl(listen_fd, F_SETOWN, getpid()) < 0) { perror("fcntl SETOWN"); exit(1); }
    int flags = fcntl(listen_fd, F_GETFL);
    if (flags == -1) { perror("fcntl GETFL"); exit(1); }
    if (fcntl(listen_fd, F_SETFL, flags | FASYNC | O_NONBLOCK) < 0) { perror("fcntl SETFL"); exit(1); }

    printf("Async server started. Waiting for connections...\n");

    while (1) {
        while (!io_flag) {
            sigsuspend(&old_mask);
        }
        io_flag = 0; 

        int conn_fd;
        while ((conn_fd = accept(listen_fd, NULL, NULL)) >= 0) {
            int added = 0;
            for (int i = 0; i < MAX_CLIENTS; i++) {
                if (client_fds[i] == -1) {
                    client_fds[i] = conn_fd;
                    
                    if (fcntl(conn_fd, F_SETOWN, getpid()) < 0) perror("fcntl SETOWN");
                    int c_flags = fcntl(conn_fd, F_GETFL);
                    if (c_flags != -1) {
                        fcntl(conn_fd, F_SETFL, c_flags | FASYNC | O_NONBLOCK);
                    }
                    
                    printf("New client connected (fd: %d)\n", conn_fd);
                    added = 1;
                    break;
                }
            }
            if (!added) {
                close(conn_fd);
                fprintf(stderr, "Max clients reached\n");
            }
        }

        for (int i = 0; i < MAX_CLIENTS; i++) {
            int fd = client_fds[i];
            if (fd != -1) {
                while ((bytes_read = read(fd, buffer, BUF_SIZE)) > 0) {
                    to_uppercase_array(buffer, bytes_read);
                    write(STDOUT_FILENO, buffer, bytes_read);
                }
                
                if (bytes_read == 0) {
                    printf("Client (fd: %d) disconnected\n", fd);
                    close(fd);
                    client_fds[i] = -1;
                } 
                
                else if (bytes_read < 0) {
                    if (errno != EAGAIN && errno != EWOULDBLOCK) {
                        perror("read error");
                        close(fd);
                        client_fds[i] = -1;
                    }
                }
            }
        }
    }

    close(listen_fd);
    unlink(SOCK_PATH);
    return 0;
}
