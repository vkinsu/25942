#include <stdio.h>
#include <stdlib.h>
#include <termios.h>
#include <unistd.h>
#include <string.h>
#include <ctype.h>

#define MAXLINE 40
#define CTRL_D 4
#define CTRL_G 7
#define CTRL_W 23
#define KILL_CHAR 21
#define ERASE_CHAR 127

static struct termios orig_termios;

void disable_raw_mode(void) {
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &orig_termios);
}

void enable_raw_mode(void) {
    if (tcgetattr(STDIN_FILENO, &orig_termios) == -1) {
        perror("tcgetattr");
        exit(1);
    }
    atexit(disable_raw_mode);

    struct termios raw = orig_termios;
    raw.c_lflag &= ~(ECHO | ICANON | ISIG); 
    raw.c_cc[VMIN] = 1; 
    raw.c_cc[VTIME] = 0;

    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) == -1) {
        perror("tcsetattr");
        exit(1);
    }
}

static char line[MAXLINE + 1];
static int len = 0;

void redraw(void) {
    printf("\r");
    printf("\033[K");
    fwrite(line, 1, len, stdout);
    fflush(stdout);
}

void erase_char(void) {
    if (len > 0) {
        len--;
        redraw();
    }
}

void kill_line(void) {
    len = 0;
    redraw();
}

void erase_word(void) {
    while (len > 0 && line[len - 1] == ' ')
        len--;
    while (len > 0 && line[len - 1] != ' ')
        len--;
    redraw();
}

int is_printable(unsigned char c) {
    return c >= 32 && c < 127;
}

void add_char(char c) {
    if (c == ' ') {
        if (len < MAXLINE) {
            line[len++] = c;
            putchar(c);
            fflush(stdout);
        } else {
            putchar('\n');
            len = 0;
            line[len++] = c;
            putchar(c);
            fflush(stdout);
        }
        return;
    }

    int word_start = len;
    while (word_start > 0 && line[word_start - 1] != ' ')
        word_start--;
    int word_len = len - word_start; 

    if (word_len > 0 && len + 1 > MAXLINE) {
        char word[MAXLINE + 1];
        memcpy(word, line + word_start, word_len);
        len = word_start;
        redraw();
        putchar('\n');
        len = 0;
        for (int i = 0; i < word_len; i++) {
            line[len++] = word[i];
            putchar(word[i]);
        }
        line[len++] = c;
        putchar(c);
        fflush(stdout);
        return;
    }

    if (len >= MAXLINE) {
        putchar('\n');
        len = 0;
    }

    line[len++] = c;
    putchar(c);
    fflush(stdout);
}

int main(void) {
    enable_raw_mode();

    unsigned char c;
    while (1) {
        if (read(STDIN_FILENO, &c, 1) != 1)
            break;

        if (c == CTRL_D) {
            if (len == 0)
                break; 
            else
                putchar(CTRL_G); 
        } else if (c == ERASE_CHAR) {
            erase_char();
        } else if (c == KILL_CHAR) {
            kill_line();
        } else if (c == CTRL_W) {
            erase_word();
        } else if (is_printable(c)) {
            add_char((char)c);
        } else {
            putchar(CTRL_G);
            fflush(stdout);
        }
    }

    putchar('\n');
    return 0;
}