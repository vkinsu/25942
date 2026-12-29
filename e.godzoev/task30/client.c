#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <string.h>

#define SOCKET_PATH "/tmp/uds_socket"

int main(void) {
    int sockfd;
    struct sockaddr_un addr;
    
    const char *messages[] = {
        "Hello from client!\n",
        "This is a test message.\n",
        "Mixed CaSe TeXt 123!\n",
        "Unix domain socket example\n",
        NULL
    };
    
    if ((sockfd = socket(AF_UNIX, SOCK_STREAM, 0)) == -1) {
        perror("socket");
        return 1;
    }
    
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCKET_PATH, sizeof(addr.sun_path) - 1);
    
    printf("[Клиент] Подключение к серверу...\n");
    
    if (connect(sockfd, (struct sockaddr*)&addr, sizeof(addr)) == -1) {
        perror("connect");
        close(sockfd);
        return 1;
    }
    
    printf("[Клиент] Подключение установлено. Отправка данных...\n");
    
    for (int i = 0; messages[i] != NULL; i++) {
        ssize_t len = strlen(messages[i]);
        ssize_t written = write(sockfd, messages[i], len);
        
        if (written == -1) {
            perror("write");
            close(sockfd);
            return 1;
        }
        
        usleep(100000); 
    }
    
    printf("[Клиент] Все данные отправлены. Закрытие соединения...\n");
    
    close(sockfd);
    
    printf("[Клиент] Завершение работы.\n");
    
    return 0;
}