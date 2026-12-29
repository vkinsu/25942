#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <signal.h>
#include <fcntl.h>
#include <ctype.h>
#include <string.h>
#include <errno.h>
#include <sys/file.h>

#define SOCKET_PATH "/tmp/uds_socket_async"
#define BUF_SIZE 1024
#define MAX_CLIENTS 10

int server_fd = -1;
int clients[MAX_CLIENTS];
int num_clients = 0;
volatile sig_atomic_t got_sigio = 0;

void set_async(int fd) {
    int flags = fcntl(fd, F_GETFL);
    if (flags == -1) {
        perror("fcntl F_GETFL");
        return;
    }
    
    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK | FASYNC) == -1) {
        perror("fcntl F_SETFL");
        return;
    }
    
    if (fcntl(fd, F_SETOWN, getpid()) == -1) {
        perror("fcntl F_SETOWN");
        return;
    }
}

void sigio_handler(int sig, siginfo_t *info, void *context) {
    (void)sig;
    (void)info;
    (void)context;
    
    got_sigio = 1;
}

void handle_client_data(int client_fd) {
    char buffer[BUF_SIZE];
    ssize_t bytes_read;
    
    while ((bytes_read = read(client_fd, buffer, sizeof(buffer))) > 0) {
        for (ssize_t i = 0; i < bytes_read; i++) {
            buffer[i] = toupper((unsigned char)buffer[i]);
        }
        
        printf("[Клиент %d] ", client_fd);
        write(STDOUT_FILENO, buffer, bytes_read);
        fflush(stdout);
    }
    
    if (bytes_read == 0) {
        printf("[Сервер] Клиент %d отключился.\n", client_fd);
        close(client_fd);
        
        for (int i = 0; i < num_clients; i++) {
            if (clients[i] == client_fd) {
                clients[i] = clients[num_clients - 1];
                num_clients--;
                break;
            }
        }
    } else if (bytes_read == -1) {
        if (errno != EAGAIN && errno != EWOULDBLOCK) {
            perror("read");
            close(client_fd);
            
            for (int i = 0; i < num_clients; i++) {
                if (clients[i] == client_fd) {
                    clients[i] = clients[num_clients - 1];
                    num_clients--;
                    break;
                }
            }
        }
    }
}

void handle_new_connection(void) {
    int client_fd;
    
    while ((client_fd = accept(server_fd, NULL, NULL)) != -1) {
        if (num_clients < MAX_CLIENTS) {
            clients[num_clients++] = client_fd;
            
            set_async(client_fd);
            
            printf("[Сервер] Новый клиент подключен (fd=%d). Всего клиентов: %d\n", 
                   client_fd, num_clients);
            fflush(stdout);
        } else {
            printf("[Сервер] Максимальное количество клиентов достигнуто. Отказ.\n");
            close(client_fd);
        }
    }
    
    if (errno != EAGAIN && errno != EWOULDBLOCK) {
        perror("accept");
    }
}

int main(void) {
    struct sockaddr_un addr;
    
    unlink(SOCKET_PATH);
    
    if ((server_fd = socket(AF_UNIX, SOCK_STREAM, 0)) == -1) {
        perror("socket");
        return 1;
    }
    
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCKET_PATH, sizeof(addr.sun_path) - 1);
    
    if (bind(server_fd, (struct sockaddr*)&addr, sizeof(addr)) == -1) {
        perror("bind");
        close(server_fd);
        return 1;
    }
    
    if (listen(server_fd, 5) == -1) {
        perror("listen");
        close(server_fd);
        return 1;
    }
    
    set_async(server_fd);
    
    struct sigaction sa;
    sa.sa_sigaction = sigio_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_SIGINFO | SA_RESTART;
    
    if (sigaction(SIGIO, &sa, NULL) == -1) {
        perror("sigaction");
        close(server_fd);
        return 1;
    }
    
    printf("[Сервер] Ожидание подключений клиентов (асинхронный режим)...\n");
    printf("[Сервер] Для завершения нажмите CTRL-C\n");
    fflush(stdout);
    
    while (1) {
        pause();
        
        if (got_sigio) {
            got_sigio = 0;
            
            handle_new_connection();
            
            for (int i = 0; i < num_clients; i++) {
                handle_client_data(clients[i]);
            }
        }
    }
    
    for (int i = 0; i < num_clients; i++) {
        close(clients[i]);
    }
    
    close(server_fd);
    
    unlink(SOCKET_PATH);
    
    printf("[Сервер] Завершение работы.\n");
    
    return 0;
}