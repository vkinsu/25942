#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/select.h>
#include <ctype.h>
#include <string.h>

#define SOCKET_PATH "/tmp/uds_socket"
#define BUF_SIZE 1024
#define MAX_CLIENTS 10

int main(void) {
    int server_fd;
    struct sockaddr_un addr;
    
    int clients[MAX_CLIENTS];
    int num_clients = 0;
    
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
    
    printf("[Сервер] Ожидание подключений клиентов...\n");
    printf("[Сервер] Для завершения нажмите CTRL-C\n");
    
    while (1) {
        fd_set read_fds;
        int max_fd = server_fd;
        
        FD_ZERO(&read_fds);
        FD_SET(server_fd, &read_fds);
        
        for (int i = 0; i < num_clients; i++) {
            FD_SET(clients[i], &read_fds);
            if (clients[i] > max_fd) {
                max_fd = clients[i];
            }
        }
        
        int activity = select(max_fd + 1, &read_fds, NULL, NULL, NULL);
        
        if (activity == -1) {
            perror("select");
            break;
        }
        
        if (FD_ISSET(server_fd, &read_fds)) {
            int client_fd = accept(server_fd, NULL, NULL);
            if (client_fd == -1) {
                perror("accept");
            } else {
                if (num_clients < MAX_CLIENTS) {
                    clients[num_clients++] = client_fd;
                    printf("[Сервер] Новый клиент подключен (fd=%d). Всего клиентов: %d\n", 
                           client_fd, num_clients);
                } else {
                    printf("[Сервер] Максимальное количество клиентов достигнуто. Отказ.\n");
                    close(client_fd);
                }
            }
        }
        
        for (int i = 0; i < num_clients; i++) {
            if (FD_ISSET(clients[i], &read_fds)) {
                char buffer[BUF_SIZE];
                ssize_t bytes_read = read(clients[i], buffer, sizeof(buffer));
                
                if (bytes_read > 0) {
                    for (ssize_t j = 0; j < bytes_read; j++) {
                        buffer[j] = toupper((unsigned char)buffer[j]);
                    }
                    
                    printf("[Клиент %d] ", clients[i]);
                    write(STDOUT_FILENO, buffer, bytes_read);
                    
                } else if (bytes_read == 0) {
                    printf("[Сервер] Клиент %d отключился.\n", clients[i]);
                    close(clients[i]);
                    
                    clients[i] = clients[num_clients - 1];
                    num_clients--;
                    i--; 
                    
                } else {
                    perror("read");
                    close(clients[i]);
                    clients[i] = clients[num_clients - 1];
                    num_clients--;
                    i--;
                }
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