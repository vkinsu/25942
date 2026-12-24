#define _POSIX_C_SOURCE 200112L
#include <stdio.h>
#include <time.h>
#include <stdlib.h>

int main(void)
{
    time_t now;
    struct tm *sp;
    char *text;

    if (setenv("TZ", "PST8", 1) == -1) {
        perror("setenv");
        return EXIT_FAILURE;
    }
    tzset();

    now = time(NULL);
    if (now == (time_t)-1) {
        fprintf(stderr, "Cannot obtain current time.\n");
        return EXIT_FAILURE;
    }

    text = ctime(&now);
    if (text == NULL) {
        fprintf(stderr, "Cannot format date and time.\n");
        return EXIT_FAILURE;
    }
    printf("%s", text);

    sp = localtime(&now);
    if (sp == NULL) {
        fprintf(stderr, "Cannot convert date and time.\n");
        return EXIT_FAILURE;
    }
    printf("%02d/%02d/%04d %02d:%02d %s\n",
           sp->tm_mon + 1, sp->tm_mday, sp->tm_year + 1900,
           sp->tm_hour, sp->tm_min, tzname[sp->tm_isdst > 0 ? 1 : 0]);

    return fflush(stdout) == EOF ? EXIT_FAILURE : EXIT_SUCCESS;
}
