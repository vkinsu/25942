#define _POSIX_C_SOURCE 200809L
#include <sys/types.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>


int main(int argc, char *argv[])
{
    pid_t pid;

    if (argc != 2) {
        fprintf(stderr, "Usage: %s file\n", argv[0]);
        return EXIT_FAILURE;
    }
    fflush(NULL);
    pid = fork();
    if (pid == -1) {
        perror("fork");
        return EXIT_FAILURE;
    }
    if (pid == 0) {
        int fd = open(argv[1], O_RDONLY);
        if (fd == -1) {
            perror("open");
            _exit(1);
        }
        if (fd != STDIN_FILENO) {
            if (dup2(fd, STDIN_FILENO) == -1) {
                perror("dup2");
                _exit(1);
            }
            close(fd);
        }
        execlp("cat", "cat", (char *)NULL);
        perror("execlp cat");
        _exit(127);
    }
    printf("Parent: child PID = %ld\n", (long)pid);
    printf("Parent: no waiting; output order is unspecified.\n");
    return EXIT_SUCCESS;
}
