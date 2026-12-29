#ifndef STUDENT_SHELL_H
#define STUDENT_SHELL_H
#include <stddef.h>
#define MAX_JOBS 64
#define MAX_ARGS 128
#define MAX_LINE 65536
struct command {
    char *cmdargs[MAX_ARGS + 1];
    size_t argc;
    char *infile;
    char *outfile;
    int append;
    int background;
};
struct parsed_line {
    char *storage;
    struct command cmds[MAX_JOBS];
    size_t count;
};
int promptline(char **line);
int parseline(const char *line, struct parsed_line *parsed);
void free_parsed(struct parsed_line *parsed);
void reap_children(void);
#endif
