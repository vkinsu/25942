/* Task 7: mmap-based line lookup, with task 6 alarm timeout. */
#define _POSIX_C_SOURCE 200112L
#define _FILE_OFFSET_BITS 64
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <stdint.h>
#include <sys/time.h>
#include <sys/select.h>
#include <unistd.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <ctype.h>
#include <fcntl.h>
#include <limits.h>
typedef size_t Offset;
#define WAIT_SECONDS 5
#define BLOCK_SIZE 4096

typedef struct {
    Offset offset;
    Offset length;             /* Bytes, including the line ending if present. */
} Line;

enum InputResult { INPUT_ERROR = -1, INPUT_TIMEOUT, INPUT_OK,
                   INPUT_EOF, INPUT_TOO_LONG };

static int append_line(Line **lines, size_t *count, size_t *capacity,
                       Offset offset, Offset length)
{
    if (*count == *capacity) {
        size_t next = *capacity ? *capacity * 2 : 32;
        Line *replacement;
        if (next < *capacity || next > (size_t)-1 / sizeof **lines) {
            errno = ENOMEM;
            return -1;
        }
        replacement = (Line *)realloc(*lines, next * sizeof **lines);
        if (replacement == NULL) return -1;
        *lines = replacement;
        *capacity = next;
    }
    (*lines)[*count].offset = offset;
    (*lines)[*count].length = length;
    ++*count;
    return 0;
}

/* The mapped region is not a NUL-terminated C string. */
static int build_index(const char *data, size_t file_size,
                       Line **lines, size_t *count)
{
    size_t i, start = 0, capacity = 0;
    *lines = NULL;
    *count = 0;
    for (i = 0; i < file_size; ++i) {
        if (data[i] == '\n') {
            size_t after_newline = i + 1;
            if (append_line(lines, count, &capacity, start,
                            after_newline - start) < 0) return -1;
            start = after_newline;
        }
    }
    if (start < file_size)
        return append_line(lines, count, &capacity, start, file_size - start);
    return 0;
}

static int print_range(const char *data, size_t start, size_t length,
                       int add_newline)
{
    size_t remaining = length;
    const char *p = data + start;
    /* Bound each printf by the remaining mapped bytes, not by a NUL byte.
     * Input is an ordinary text file without embedded NUL characters. */
    while (remaining > 0) {
        int chunk = remaining > BLOCK_SIZE ? BLOCK_SIZE : (int)remaining;
        if (printf("%.*s", chunk, p) < 0) return -1;
        p += chunk;
        remaining -= (size_t)chunk;
    }
    if (add_newline && length > 0 && data[start + length - 1] != '\n')
        if (printf("\n") < 0) return -1;
    return 0;
}

static volatile sig_atomic_t expired = 0;

static void on_alarm(int signal_number)
{
    (void)signal_number;
    expired = 1;               /* No printf, allocation or file I/O here. */
}

static int initialize_input(void)
{
    struct sigaction action;
    memset(&action, 0, sizeof action);
    action.sa_handler = on_alarm;
    sigemptyset(&action.sa_mask);
    action.sa_flags = 0;       /* In particular, do not set SA_RESTART. */
    return sigaction(SIGALRM, &action, NULL);
}

static int read_number_text(char *text, size_t capacity)
{
    sigset_t alarm_set, old_mask, wait_mask, pending;
    int flags, result = INPUT_ERROR, too_long = 0, saved_errno;
    size_t used = 0;
    sigemptyset(&alarm_set);
    sigaddset(&alarm_set, SIGALRM);
    if (sigprocmask(SIG_BLOCK, &alarm_set, &old_mask) < 0) return INPUT_ERROR;
    flags = fcntl(STDIN_FILENO, F_GETFL);
    if (flags < 0) {
        saved_errno = errno;
        sigprocmask(SIG_SETMASK, &old_mask, NULL);
        errno = saved_errno;
        return INPUT_ERROR;
    }
    if (fcntl(STDIN_FILENO, F_SETFL, flags | O_NONBLOCK) < 0) {
        saved_errno = errno;
        sigprocmask(SIG_SETMASK, &old_mask, NULL);
        errno = saved_errno;
        return INPUT_ERROR;
    }
    expired = 0;
    wait_mask = old_mask;
    sigdelset(&wait_mask, SIGALRM);
    alarm(WAIT_SECONDS);
    for (;;) {
        fd_set input;
        int ready;
        char ch;
        int value;
        if (expired) { result = INPUT_TIMEOUT; break; }
        FD_ZERO(&input);
        FD_SET(STDIN_FILENO, &input);
        /* Atomically unblock SIGALRM while waiting: no check/read race. */
        ready = pselect(STDIN_FILENO + 1, &input, NULL, NULL, NULL, &wait_mask);
        if (ready < 0) {
            if (errno == EINTR) continue;
            break;
        }
        /* stdin is unbuffered, so pselect cannot miss buffered input. */
        errno = 0;
        value = fgetc(stdin);
        if (value == EOF) {
            if (ferror(stdin)) {
                int input_errno = errno;
                clearerr(stdin);
                if (input_errno == EINTR || input_errno == EAGAIN ||
                    input_errno == EWOULDBLOCK) continue;
                errno = input_errno != 0 ? input_errno : EIO;
                break;
            }
            result = used || too_long ?
                     (too_long ? INPUT_TOO_LONG : INPUT_OK) : INPUT_EOF;
            break;
        }
        ch = (char)value;
        if (ch == '\n') {
            result = too_long ? INPUT_TOO_LONG : INPUT_OK;
            break;
        }
        if (used + 1 < capacity) text[used++] = ch;
        else too_long = 1;
    }
    saved_errno = errno;
    alarm(0);
    /* The timer may have expired while SIGALRM was blocked after pselect. */
    if (sigpending(&pending) == 0 && sigismember(&pending, SIGALRM))
        result = INPUT_TIMEOUT;
    if (expired) result = INPUT_TIMEOUT;
    text[used] = '\0';
    if (fcntl(STDIN_FILENO, F_SETFL, flags) < 0) {
        result = INPUT_ERROR;
        saved_errno = errno;
    }
    if (sigprocmask(SIG_SETMASK, &old_mask, NULL) < 0) {
        result = INPUT_ERROR;
        saved_errno = errno;
    }
    errno = saved_errno;
    return result;
}
int main(int argc, char **argv)
{
    int fd = -1, status = EXIT_SUCCESS;
    struct stat info;
    char *data = MAP_FAILED;
    Line *lines = NULL;
    size_t count = 0;
    size_t file_size = 0;
    if (argc != 2) {
        fprintf(stderr, "Usage: %s text-file\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (setvbuf(stdin, NULL, _IONBF, 0) != 0) {
        fprintf(stderr, "Cannot configure standard input.\n");
        return EXIT_FAILURE;
    }
    fd = open(argv[1], O_RDONLY);
    if (fd < 0) { perror("open"); return EXIT_FAILURE; }
    if (fstat(fd, &info) == -1) {
        perror("fstat");
        status = EXIT_FAILURE;
        goto cleanup;
    }
    if (!S_ISREG(info.st_mode)) {
        fprintf(stderr, "Input must be a regular file.\n");
        status = EXIT_FAILURE;
        goto cleanup;
    }
    if (info.st_size < 0 || (uintmax_t)info.st_size > (uintmax_t)SIZE_MAX) {
        fprintf(stderr, "File is too large for this address space.\n");
        status = EXIT_FAILURE;
        goto cleanup;
    }
    file_size = (size_t)info.st_size;
    /* mmap() with zero length is invalid; handle an empty file separately. */
    if (file_size > 0) {
        data = mmap(NULL, file_size, PROT_READ, MAP_PRIVATE, fd, 0);
        if (data == MAP_FAILED) {
            perror("mmap");
            status = EXIT_FAILURE;
            goto cleanup;
        }
        if (build_index(data, file_size, &lines, &count) < 0) {
            perror("build_index");
            status = EXIT_FAILURE;
            goto cleanup;
        }
    }
    printf("Lines: %llu\n", (unsigned long long)count);
#ifdef PRINT_INDEX
    {
        size_t i;
        printf("Number  Offset  Length (bytes, including newline)\n");
        for (i = 0; i < count; ++i)
            printf("%llu  %lld  %lld\n", (unsigned long long)(i + 1),
                   (long long)lines[i].offset, (long long)lines[i].length);
    }
#endif
    if (count == 0) { printf("The file is empty.\n"); goto cleanup; }
    if (initialize_input() < 0) {
        perror("initialize_input");
        status = EXIT_FAILURE;
        goto cleanup;
    }
    for (;;) {
        char text[128], *end;
        long long number;
        int result;
        printf("Line number (1..%llu, 0 = exit), %d seconds: ",
               (unsigned long long)count, WAIT_SECONDS);
        if (fflush(stdout) == EOF) {
            status = EXIT_FAILURE;
            break;
        }
        result = read_number_text(text, sizeof text);
        if (result == INPUT_TIMEOUT) {
            printf("\nTime is up. Full file:\n");
            if (print_range(data, 0, file_size, 0) < 0) {
                perror("print file");
                status = EXIT_FAILURE;
            }
            break;
        }
        if (result == INPUT_EOF) { printf("\n"); break; }
        if (result == INPUT_ERROR) {
            perror("input");
            status = EXIT_FAILURE;
            break;
        }
        if (result == INPUT_TOO_LONG) {
            printf("Input is too long.\n");
            continue;
        }
        errno = 0;
        number = strtoll(text, &end, 10);
        if (end == text || errno == ERANGE) {
            printf("Enter an integer.\n");
            continue;
        }
        while (isspace((unsigned char)*end)) ++end;
        if (*end != '\0') { printf("Enter an integer.\n"); continue; }
        if (number == 0) break;
        if (number < 1 || (unsigned long long)number > count) {
            printf("No such line.\n");
            continue;
        }
        if (print_range(data, lines[number - 1].offset,
                        lines[number - 1].length, 1) < 0) {
            perror("print line");
            status = EXIT_FAILURE;
            break;
        }
    }
cleanup:
    free(lines);
    if (data != MAP_FAILED && munmap(data, file_size) == -1) {
        perror("munmap");
        status = EXIT_FAILURE;
    }
    if (fd >= 0 && close(fd) == -1) {
        perror("close");
        status = EXIT_FAILURE;
    }
    if (fflush(stdout) == EOF) status = EXIT_FAILURE;
    return status;
}
