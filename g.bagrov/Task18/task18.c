#define _POSIX_C_SOURCE 200112L
#include <sys/types.h>
#include <sys/stat.h>
#include <pwd.h>
#include <grp.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int show(const char *path)
{
    struct stat st;
    struct passwd *pw;
    struct group *gr;
    struct tm *tm;
    char mode[11], owner[256], group[256], size[64], date[64];
    char *name, *base;
    size_t n, i;
    const mode_t bits[9] = { S_IRUSR, S_IWUSR, S_IXUSR,
                           S_IRGRP, S_IWGRP, S_IXGRP,
                           S_IROTH, S_IWOTH, S_IXOTH };
    const char letters[] = "rwxrwxrwx";
    if (lstat(path, &st) == -1) { perror(path); return -1; }
    mode[0] = S_ISDIR(st.st_mode) ? 'd' : S_ISREG(st.st_mode) ? '-' : '?';
    for (i = 0; i < 9; ++i) mode[i + 1] = st.st_mode & bits[i] ? letters[i] : '-';
    mode[10] = '\0';
    pw = getpwuid(st.st_uid);
    if (pw) snprintf(owner, sizeof owner, "%s", pw->pw_name);
    else snprintf(owner, sizeof owner, "%ju", (uintmax_t)st.st_uid);
    gr = getgrgid(st.st_gid);
    if (gr) snprintf(group, sizeof group, "%s", gr->gr_name);
    else snprintf(group, sizeof group, "%ju", (uintmax_t)st.st_gid);
    size[0] = '\0';
    if (S_ISREG(st.st_mode)) snprintf(size, sizeof size, "%jd", (intmax_t)st.st_size);
    tm = localtime(&st.st_mtime);
    if (tm == NULL || strftime(date, sizeof date, "%Y-%m-%d %H:%M:%S", tm) == 0)
        strcpy(date, "unknown");
    name = malloc(strlen(path) + 1);
    if (name == NULL) { perror("malloc"); return -1; }
    strcpy(name, path);
    n = strlen(name);
    while (n > 1 && name[n - 1] == '/') name[--n] = '\0';
    base = strrchr(name, '/');
    base = n == 1 && name[0] == '/' ? name : base ? base + 1 : name;
    printf("%s %5ju %-16s %-16s %12s %s %s\n", mode,
           (uintmax_t)st.st_nlink, owner, group, size, date, base);
    free(name);
    return 0;
}

int main(int argc, char **argv)
{
    int i, failed = 0;
    if (argc == 1) failed = show(".") != 0;
    for (i = 1; i < argc; ++i) if (show(argv[i]) != 0) failed = 1;
    if (fflush(stdout) == EOF) { perror("stdout"); failed = 1; }
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
