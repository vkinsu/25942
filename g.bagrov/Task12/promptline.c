#define _POSIX_C_SOURCE 200112L
#include <sys/types.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include "shell.h"

/* 1: line, 2: discarded invalid line, 0: EOF, -1: fatal error. */
int promptline(char **line)
{
    size_t size = 128, used = 0;
    int ch, overflow = 0;
    char *data = malloc(size);
    if (data == NULL) { perror("malloc"); return -1; }
    if (isatty(STDIN_FILENO)) { fputs("mini$ ", stdout); fflush(stdout); }
    for (;;) {
        errno = 0;
        ch = fgetc(stdin);
        if (ch == EOF) {
            if (ferror(stdin) && errno == EINTR) {
                clearerr(stdin);
                reap_children();
                continue;
            }
            if (ferror(stdin)) { perror("stdin"); free(data); return -1; }
            if (used == 0 && !overflow) { free(data); return 0; }
            break;
        }
        if (ch == '\n') break;
        if (used == MAX_LINE || ch == '\0') { overflow = 1; continue; }
        if (overflow) continue;
        if (used + 1 == size) {
            char *replacement;
            size *= 2;
            replacement = realloc(data, size);
            if (replacement == NULL) { perror("realloc"); free(data); return -1; }
            data = replacement;
        }
        data[used++] = (char)ch;
    }
    if (overflow) {
        fputs("Input line too long or contains a NUL byte.\n", stderr);
        free(data);
        return 2;
    }
    data[used] = '\0';
    *line = data;
    return 1;
}
