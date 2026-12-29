#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <string.h>

#define SOCKET_PATH "/tmp/uds_socket_async"

int main(int argc, char *argv[]) {
    int sockfd;
    struct sockaddr_un addr;
    
    const char *client_id = (argc > 1) ? argv[1] : "unknown";
    
    char messages[4][128];
    snprintf(messages[0], sizeof(messages[0]), "Hello from client %s!\n", client_id);
    snprintf(messages[1], sizeof(messages[1]), "This is test from %s.\n", client_id);
    snprintf(messages[2], sizeof(messages[2]), "Mixed CaSe FrOm %s 123!\n", client_id);
    snprintf(messages[3], sizeof(messages[3]), "Client %s signing off.\n", client_id);
    
    if ((sockfd = socket(AF_UNIX, SOCK_STREAM, 0)) == -1) {
        perror("socket");
        return 1;
    }
    
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCKET_PATH, sizeof(addr.sun_path) - 1);
    
    printf("[Клиент %s] Подключение к серверу...\n", client_id);
    
    if (connect(sockfd, (struct sockaddr*)&addr, sizeof(addr)) == -1) {
        perror("connect");
        close(sockfd);
        return 1;
    }
    
    printf("[Клиент %s] Подключение установлено. Отправка данных...\n", client_id);
    
    for (int i = 0; i < 4; i++) {
        ssize_t len = strlen(messages[i]);
        ssize_t written = write(sockfd, messages[i], len);
        
        if (written == -1) {
            perror("write");
            close(sockfd);
            return 1;
        }
        
        usleep(200000);
    }
    
    printf("[Клиент %s] Все данные отправлены. Закрытие соединения...\n", client_id);
    
    close(sockfd);
    
    printf("[Клиент %s] Завершение работы.\n", client_id);
    
    return 0;
}