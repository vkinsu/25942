#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include "lab_execvpe.h"

int main(int argc, char *argv[])
{
    char path[] = "PATH=/usr/bin:/bin";
    char message[] = "LAB_MESSAGE=Hello_from_new_environment";
    char *new_environment[] = {path, message, NULL};
    int saved_errno;

    if (argc < 2) {
        fprintf(stderr, "Usage: %s command [argument ...]\n", argv[0]);
        return EXIT_FAILURE;
    }
    lab_execvpe(argv[1], &argv[1], new_environment);
    saved_errno = errno;
    perror("lab_execvpe");
    return saved_errno == ENOENT ? 127 : 126;
}
