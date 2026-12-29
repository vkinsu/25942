#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <ctype.h>
#include <string.h>

#define SOCKET_PATH "/tmp/uds_socket"
#define BUF_SIZE 1024

int main(void) {
    int server_fd, client_fd;
    struct sockaddr_un addr;
    char buffer[BUF_SIZE];
    ssize_t bytes_read;
    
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
    
    if (listen(server_fd, 1) == -1) {
        perror("listen");
        close(server_fd);
        return 1;
    }
    
    printf("[Сервер] Ожидание подключения клиента...\n");
    
    if ((client_fd = accept(server_fd, NULL, NULL)) == -1) {
        perror("accept");
        close(server_fd);
        return 1;
    }
    
    printf("[Сервер] Клиент подключен. Получение данных...\n");
    
    while ((bytes_read = read(client_fd, buffer, sizeof(buffer))) > 0) {
        for (ssize_t i = 0; i < bytes_read; i++) {
            buffer[i] = toupper((unsigned char)buffer[i]);
        }
        
        write(STDOUT_FILENO, buffer, bytes_read);
    }
    
    if (bytes_read == -1) {
        perror("read");
    }
    
    printf("\n[Сервер] Соединение закрыто клиентом. Завершение работы.\n");
    
    close(client_fd);
    close(server_fd);
    
    unlink(SOCKET_PATH);
    
    return 0;
}