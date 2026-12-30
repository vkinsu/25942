/* Solaris/OpenIndiana/POSIX: parse with getopt, execute RIGHT TO LEFT. */
#define _POSIX_C_SOURCE 200112L
#include <sys/types.h>
#include <sys/resource.h>
#include <unistd.h>
#include <ulimit.h>
#include <inttypes.h>
#include <limits.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern char **environ;

typedef struct {
    int option;
    char *argument;
    long number;
} Action;

static void usage(const char *name)
{
    printf("Usage: %s [options]\n"
           "Actions run RIGHT TO LEFT, including letters in option groups.\n"
           "  -i           real/effective user and group IDs\n"
           "  -s           become process group leader (setpgid)\n"
           "  -p           PID, parent PID and process group ID\n"
           "  -u           print file-size ulimit (512-byte blocks)\n"
           "  -U NUMBER    set file-size ulimit (512-byte blocks)\n"
           "  -c           print soft core-file limit (bytes)\n"
           "  -C NUMBER    set soft core-file limit (bytes)\n"
           "  -d           print current working directory\n"
           "  -v           print the environment\n"
           "  -V NAME=VALUE  add or replace an environment variable\n",
           name);
}

static int parse_number(const char *text, long *value)
{
    const unsigned char *p = (const unsigned char *)text;
    char *end;
    if (*p == '\0') return -1;
    for (; *p != '\0'; ++p)
        if (*p < '0' || *p > '9') return -1;
    errno = 0;
    *value = strtol(text, &end, 10);
    return errno == ERANGE || *end != '\0' || *value < 0 ? -1 : 0;
}

static int append_action(Action **list, size_t *count, size_t *capacity,
                         Action action)
{
    if (*count == *capacity) {
        size_t next = *capacity ? *capacity * 2 : 16;
        Action *replacement;
        if (next < *capacity || next > (size_t)-1 / sizeof **list) {
            errno = ENOMEM;
            return -1;
        }
        replacement = realloc(*list, next * sizeof **list);
        if (replacement == NULL) return -1;
        *list = replacement;
        *capacity = next;
    }
    (*list)[(*count)++] = action;
    return 0;
}

static int print_directory(void)
{
    size_t capacity = 128;
    for (;;) {
        char *buffer = malloc(capacity);
        int saved_errno;
        if (buffer == NULL) return -1;
        if (getcwd(buffer, capacity) != NULL) {
            int result = printf("cwd=%s\n", buffer);
            free(buffer);
            return result < 0 ? -1 : 0;
        }
        saved_errno = errno;
        free(buffer);
        if (saved_errno != ERANGE) { errno = saved_errno; return -1; }
        if (capacity > (size_t)-1 / 2) { errno = ENOMEM; return -1; }
        capacity *= 2;
    }
}

static int set_environment(const char *assignment)
{
    const char *equal = strchr(assignment, '=');
    size_t length = (size_t)(equal - assignment);
    char *name = malloc(length + 1);
    int result, saved_errno;
    if (name == NULL) return -1;
    memcpy(name, assignment, length);
    name[length] = '\0';
    result = setenv(name, equal + 1, 1);
    saved_errno = errno;
    if (result == 0 && printf("environment updated: %s\n", name) < 0) {
        result = -1;
        saved_errno = errno;
    }
    free(name);
    errno = saved_errno;
    return result;
}

static int execute(const Action *action)
{
    struct rlimit limit;
    long result;
    char **entry;

    switch (action->option) {
    case 'i':
        return printf("uid=%ju euid=%ju gid=%ju egid=%ju\n",
                      (uintmax_t)getuid(), (uintmax_t)geteuid(),
                      (uintmax_t)getgid(), (uintmax_t)getegid()) < 0 ? -1 : 0;
    case 's':
        if (setpgid(0, 0) == -1) return -1;
        return printf("setpgid: pgid=%jd\n", (intmax_t)getpgrp()) < 0 ? -1 : 0;
    case 'p':
        return printf("pid=%jd ppid=%jd pgid=%jd\n", (intmax_t)getpid(),
                      (intmax_t)getppid(), (intmax_t)getpgrp()) < 0 ? -1 : 0;
    case 'u':
        /* -1 alone is not sufficient to detect an error from ulimit(). */
        errno = 0;
        result = ulimit(UL_GETFSIZE);
        if (result == -1 && errno != 0) return -1;
        if (getrlimit(RLIMIT_FSIZE, &limit) == -1) return -1;
        if (limit.rlim_cur == RLIM_INFINITY)
            return printf("ulimit: unlimited (512-byte blocks)\n") < 0 ? -1 : 0;
        return printf("ulimit: %ld blocks (512 bytes per block)\n", result) < 0 ? -1 : 0;
    case 'U':
        errno = 0;
        result = ulimit(UL_SETFSIZE, action->number);
        if (result == -1 && errno != 0) return -1;
        return printf("ulimit set: %ld blocks\n", action->number) < 0 ? -1 : 0;
    case 'c':
        if (getrlimit(RLIMIT_CORE, &limit) == -1) return -1;
        if (limit.rlim_cur == RLIM_INFINITY)
            return printf("core limit: unlimited\n") < 0 ? -1 : 0;
        return printf("core limit: %ju bytes\n", (uintmax_t)limit.rlim_cur) < 0 ? -1 : 0;
    case 'C':
        if (getrlimit(RLIMIT_CORE, &limit) == -1) return -1;
        /* Change the soft limit only; keep the inherited hard limit. */
        limit.rlim_cur = (rlim_t)action->number;
        if (setrlimit(RLIMIT_CORE, &limit) == -1) return -1;
        return printf("core limit set: %ld bytes\n", action->number) < 0 ? -1 : 0;
    case 'd':
        return print_directory();
    case 'v':
        if (printf("Environment:\n") < 0) return -1;
        for (entry = environ; *entry != NULL; ++entry)
            if (printf("%s\n", *entry) < 0) return -1;
        return 0;
    case 'V':
        return set_environment(action->argument);
    default:
        errno = EINVAL;
        return -1;
    }
}

int main(int argc, char **argv)
{
    Action *actions = NULL;
    size_t count = 0, capacity = 0;
    int option, failed = 0;

    if (argc == 1) {
        usage(argv[0]);
        return fflush(stdout) == EOF ? EXIT_FAILURE : EXIT_SUCCESS;
    }
    opterr = 0;
    /* Phase 1: parse and validate, without executing any action. */
    while ((option = getopt(argc, argv, ":ispuU:cC:dvV:")) != -1) {
        Action action;
        if (option == '?' || option == ':') {
            fprintf(stderr, option == ':' ? "Option -%c needs an argument.\n"
                                         : "Unknown option: -%c\n", optopt);
            free(actions);
            return EXIT_FAILURE;
        }
        action.option = option;
        action.argument = optarg;
        action.number = 0;
        if (option == 'U' || option == 'C') {
            if (parse_number(optarg, &action.number) == -1) {
                fprintf(stderr, "Option -%c requires a nonnegative decimal integer: %s\n",
                        option, optarg);
                free(actions);
                return EXIT_FAILURE;
            }
            if ((option == 'U' && (uintmax_t)action.number >
                 (uintmax_t)RLIM_INFINITY / 512) ||
                (option == 'C' &&
                 ((uintmax_t)(rlim_t)action.number != (uintmax_t)action.number ||
                  (rlim_t)action.number == RLIM_INFINITY))) {
                fprintf(stderr, "Value for -%c is outside the supported range.\n", option);
                free(actions);
                return EXIT_FAILURE;
            }
        }
        if (option == 'V') {
            const char *equal = strchr(optarg, '=');
            if (equal == NULL || equal == optarg) {
                fprintf(stderr, "Option -V requires NAME=VALUE with a nonempty name.\n");
                free(actions);
                return EXIT_FAILURE;
            }
        }
        if (append_action(&actions, &count, &capacity, action) == -1) {
            perror("save action");
            free(actions);
            return EXIT_FAILURE;
        }
    }
    if (optind < argc) {
        fprintf(stderr, "Unexpected operand: %s\n", argv[optind]);
        free(actions);
        return EXIT_FAILURE;
    }
    /* Phase 2: reverse the parsed sequence, not the raw argv array. */
    while (count > 0) {
        const Action *action = &actions[--count];
        if (execute(action) == -1) {
            int saved_errno = errno;
            fprintf(stderr, "Option -%c failed: %s\n", action->option,
                    strerror(saved_errno));
            failed = 1;
        }
    }
    free(actions);
    if (fflush(stdout) == EOF) {
        perror("stdout");
        failed = 1;
    }
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
