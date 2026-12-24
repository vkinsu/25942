#define _POSIX_C_SOURCE 200112L
#include <sys/types.h>
#include <sys/wait.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    FILE *channel;
    unsigned char buffer[4096];
    size_t n;
    int status, failed = 0;
    struct sigaction action;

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
    channel = popen("LC_ALL=C /usr/bin/tr '[:lower:]' '[:upper:]'", "w");
    if (channel == NULL) { perror("popen"); return EXIT_FAILURE; }
    while ((n = fread(buffer, 1, sizeof buffer, stdin)) > 0) {
        if (fwrite(buffer, 1, n, channel) != n) {
            perror("write to command");
            failed = 1;
            break;
        }
    }
    if (ferror(stdin)) { perror("read stdin"); failed = 1; }
    if (fflush(channel) == EOF) { perror("flush command input"); failed = 1; }
    status = pclose(channel);
    if (status == -1) { perror("pclose"); failed = 1; }
    else if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        fprintf(stderr, "Uppercase command failed.\n");
        failed = 1;
    }
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
