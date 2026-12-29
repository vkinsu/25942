#define _POSIX_C_SOURCE 200112L
#include <sys/types.h>
#include <unistd.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

static int try_file(const char *path)
{
    FILE *file;
    printf("ruid=%ju euid=%ju\n", (uintmax_t)getuid(), (uintmax_t)geteuid());
    fflush(stdout);
    file = fopen(path, "r+");
    if (file == NULL) { perror(path); return -1; }
    printf("fopen(r+): success\n");
    if (fclose(file) == EOF) { perror("fclose"); return -1; }
    return 0;
}

int main(int argc, char **argv)
{
    int before, after;
    uid_t real_uid;
    if (argc != 2) {
        fprintf(stderr, "Usage: %s data_file\n", argv[0]);
        return EXIT_FAILURE;
    }
    puts("Before setuid:");
    before = try_file(argv[1]);
    real_uid = getuid();
    if (setuid(real_uid) == -1) { perror("setuid"); return EXIT_FAILURE; }
    if (getuid() != geteuid()) {
        fputs("Real and effective UIDs still differ.\n", stderr);
        return EXIT_FAILURE;
    }
    puts("After setuid(getuid()):");
    after = try_file(argv[1]);
    return before == 0 && after == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
