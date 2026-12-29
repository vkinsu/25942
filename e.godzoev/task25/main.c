#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <ctype.h>
#include <sys/wait.h>
#include <string.h>

#define BUF_SIZE 1024

int main(void) {
    int pipefd[2];
    pid_t pid;
    
    if (pipe(pipefd) == -1) {
        perror("pipe");
        return 1;
    }
    
    pid = fork();
    
    if (pid == -1) {
        perror("fork");
        return 1;
    }
    
    if (pid == 0) {
        close(pipefd[1]);
        
        char buffer[BUF_SIZE];
        ssize_t bytes_read;
        
        while ((bytes_read = read(pipefd[0], buffer, sizeof(buffer))) > 0) {
            for (ssize_t i = 0; i < bytes_read; i++) {
                buffer[i] = toupper((unsigned char)buffer[i]);
            }
            
            write(STDOUT_FILENO, buffer, bytes_read);
        }
        
        if (bytes_read == -1) {
            perror("read");
            return 1;
        }
        
        close(pipefd[0]);
        
        exit(0);
    } else {
        close(pipefd[0]);
        
        const char *messages[] = {
            "Hello there!\n",
            "General Kenobi. You are a bold one.\n",
            "Your move.\n",
            "You fool. I've been trained your Jedi arts by Count Dooku. Attack, Kenobi!\n",
            NULL
        };
        
        for (int i = 0; messages[i] != NULL; i++) {
            ssize_t len = strlen(messages[i]);
            ssize_t written = write(pipefd[1], messages[i], len);
            
            if (written == -1) {
                perror("write");
                close(pipefd[1]);
                return 1;
            }
            
            usleep(100000); 
        }
        
        close(pipefd[1]);
        
        int status;
        if (waitpid(pid, &status, 0) == -1) {
            perror("waitpid");
            return 1;
        }
        
        if (WIFEXITED(status)) {
            printf("\n[Kenobi] How uncivilized... %d\n", WEXITSTATUS(status));
        }
    }
    
    return 0;
}