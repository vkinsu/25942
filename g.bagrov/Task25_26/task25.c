#define _POSIX_C_SOURCE 200112L
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <signal.h>
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int write_all(int fd, const unsigned char *data, size_t length)
{
    while (length > 0) {
        ssize_t n = write(fd, data, length);
        if (n < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        if (n == 0) { errno = EIO; return -1; }
        data += n;
        length -= (size_t)n;
    }
    return 0;
}

static int convert_text(int input)
{
    unsigned char buffer[4096];
    for (;;) {
        ssize_t n = read(input, buffer, sizeof buffer);
        size_t i;
        if (n < 0) {
            if (errno == EINTR) continue;
            perror("child read");
            return EXIT_FAILURE;
        }
        if (n == 0) return EXIT_SUCCESS;
        for (i = 0; i < (size_t)n; ++i)
            buffer[i] = (unsigned char)toupper(buffer[i]);
        if (write_all(STDOUT_FILENO, buffer, (size_t)n) == -1) {
            perror("child write stdout");
            return EXIT_FAILURE;
        }
    }
}

int main(int argc, char **argv)
{
    int channel[2], status, failed = 0;
    pid_t pid;
    struct sigaction action;
    unsigned char buffer[4096];

    if (argc != 1) {
        fprintf(stderr, "Usage: %s < text-file\n", argv[0]);
        return EXIT_FAILURE;
    }
    memset(&action, 0, sizeof action);
    action.sa_handler = SIG_IGN;
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGPIPE, &action, NULL) == -1) {
        perror("sigaction");
        return EXIT_FAILURE;
    }
    if (pipe(channel) == -1) { perror("pipe"); return EXIT_FAILURE; }
    pid = fork();
    if (pid == -1) {
        perror("fork");
        close(channel[0]);
        close(channel[1]);
        return EXIT_FAILURE;
    }
    if (pid == 0) {
        int code;
        close(channel[1]);
        code = convert_text(channel[0]);
        if (close(channel[0]) == -1) {
            perror("child close");
            code = EXIT_FAILURE;
        }
        _exit(code);
    }
    close(channel[0]);
    for (;;) {
        ssize_t n = read(STDIN_FILENO, buffer, sizeof buffer);
        if (n < 0) {
            if (errno == EINTR) continue;
            perror("parent read stdin");
            failed = 1;
            break;
        }
        if (n == 0) break;
        if (write_all(channel[1], buffer, (size_t)n) == -1) {
            perror("parent write pipe");
            failed = 1;
            break;
        }
    }
    if (close(channel[1]) == -1) { perror("parent close"); failed = 1; }
    while (waitpid(pid, &status, 0) == -1) {
        if (errno == EINTR) continue;
        perror("waitpid");
        return EXIT_FAILURE;
    }
    if (!WIFEXITED(status) || WEXITSTATUS(status) != EXIT_SUCCESS) {
        fprintf(stderr, "Child process failed.\n");
        failed = 1;
    }
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
