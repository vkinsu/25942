#define _POSIX_C_SOURCE 200112L
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "shell.h"

static void child_notice(int sig) { (void)sig; }

void reap_children(void)
{
    int saved = errno;
    while (waitpid(-1, NULL, WNOHANG) > 0) { }
    errno = saved;
}

static int disposition(int sig, void (*handler)(int))
{
    struct sigaction action;
    memset(&action, 0, sizeof action);
    action.sa_handler = handler;
    sigemptyset(&action.sa_mask);
    return sigaction(sig, &action, NULL);
}

static int redirect_fd(const char *path, int target, int flags)
{
    int fd = open(path, flags, 0666);
    if (fd == -1) { perror(path); return -1; }
    if (fd != target) {
        if (dup2(fd, target) == -1) { perror("dup2"); close(fd); return -1; }
        if (close(fd) == -1) { perror("close"); return -1; }
    }
    return 0;
}

static int run_external(const struct command *cmd)
{
    pid_t child;
    int status;
    fflush(NULL);
    child = fork();
    if (child == -1) { perror("fork"); return 1; }
    if (child == 0) {
        if (disposition(SIGINT, SIG_DFL) == -1 ||
            disposition(SIGQUIT, SIG_DFL) == -1 ||
            disposition(SIGCHLD, SIG_DFL) == -1) { perror("sigaction"); _exit(126); }
        if (cmd->infile) {
            if (redirect_fd(cmd->infile, STDIN_FILENO, O_RDONLY) == -1) _exit(126);
        } else if (cmd->background) {
            if (redirect_fd("/dev/null", STDIN_FILENO, O_RDONLY) == -1) _exit(126);
        }
        if (cmd->outfile && redirect_fd(cmd->outfile, STDOUT_FILENO,
            O_WRONLY | O_CREAT | (cmd->append ? O_APPEND : O_TRUNC)) == -1) _exit(126);
        execvp(cmd->cmdargs[0], cmd->cmdargs);
        status = errno == ENOENT ? 127 : 126;
        perror(cmd->cmdargs[0]);
        _exit(status);
    }
    if (cmd->background) {
        fprintf(stderr, "[background pid %ld]\n", (long)child);
        return 0;
    }
    for (;;) {
        if (waitpid(child, &status, 0) != -1) break;
        if (errno != EINTR) { perror("waitpid"); return 1; }
    }
    if (WIFEXITED(status)) return WEXITSTATUS(status);
    if (WIFSIGNALED(status)) return 128 + WTERMSIG(status);
    return 1;
}

static int builtin(const struct command *cmd, int previous, int *leave)
{
    int is_cd = strcmp(cmd->cmdargs[0], "cd") == 0;
    int is_exit = strcmp(cmd->cmdargs[0], "exit") == 0;
    if (!is_cd && !is_exit) return -1;
    if (cmd->background || cmd->infile || cmd->outfile) {
        fputs("Builtins cd/exit require foreground mode without redirection.\n", stderr);
        return 2;
    }
    if (cmd->argc > 2) { fputs("Too many arguments for builtin.\n", stderr); return 2; }
    if (is_cd) {
        const char *path = cmd->argc == 2 ? cmd->cmdargs[1] : getenv("HOME");
        if (!path) { fputs("HOME is not set.\n", stderr); return 1; }
        if (chdir(path) == -1) { perror(path); return 1; }
        return 0;
    } else {
        long code = previous;
        if (cmd->argc == 2) {
            char *end;
            const char *p = cmd->cmdargs[1];
            if (!*p) { fputs("exit: expected integer 0..255\n", stderr); return 2; }
            for (; *p; ++p) if (*p < '0' || *p > '9') {
                fputs("exit: expected integer 0..255\n", stderr); return 2;
            }
            errno = 0;
            code = strtol(cmd->cmdargs[1], &end, 10);
            if (errno || *end || code > 255) {
                fputs("exit: expected integer 0..255\n", stderr); return 2;
            }
        }
        *leave = 1;
        return (int)code;
    }
}

int main(void)
{
    int status = 0, leave = 0, read_result;
    char *line;
    struct parsed_line parsed;
    /* Do not prefetch script input which a child may need to read. */
    if (setvbuf(stdin, NULL, _IONBF, 0) != 0) {
        fputs("Cannot disable input buffering.\n", stderr); return EXIT_FAILURE;
    }
    if (disposition(SIGCHLD, child_notice) == -1 ||
        disposition(SIGINT, SIG_IGN) == -1 || disposition(SIGQUIT, SIG_IGN) == -1) {
        perror("sigaction"); return EXIT_FAILURE;
    }
    while (!leave) {
        size_t i;
        reap_children();
        read_result = promptline(&line);
        if (read_result <= 0) { if (read_result < 0) status = 1; break; }
        if (read_result == 2) { status = 2; continue; }
        if (parseline(line, &parsed) == -1) { free(line); status = 2; continue; }
        free(line);
        for (i = 0; i < parsed.count && !leave; ++i) {
            int code = builtin(&parsed.cmds[i], status, &leave);
            status = code == -1 ? run_external(&parsed.cmds[i]) : code;
            reap_children();
        }
        free_parsed(&parsed);
    }
    reap_children();
    return status;
}
