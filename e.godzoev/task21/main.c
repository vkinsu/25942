#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>

volatile sig_atomic_t beep_count = 0;

void sigint_handler(int sig) {
    (void)sig;
    beep_count++;
    write(STDOUT_FILENO, "\a", 1);
}

static void write_number(int fd, int n) {
    char buf[20];
    int i = 0;
    int negative = 0;
    
    if (n < 0) {
        negative = 1;
        n = -n;
    }
    if (n == 0) {
        buf[i++] = '0';
    } else {
        while (n > 0 && i < (int)sizeof(buf) - 1) {
            buf[i++] = '0' + (n % 10);
            n /= 10;
        }
    }
    if (negative) {
        buf[i++] = '-';
    }
    
    for (int l = 0, r = i - 1; l < r; l++, r--) {
        char tmp = buf[l];
        buf[l] = buf[r];
        buf[r] = tmp;
    }
    write(fd, buf, i);
}

void sigquit_handler(int sig) {
    (void)sig;
    const char msg1[] = "\nПолучен SIGQUIT. Звуковой сигнал прозвучал ";
    const char msg2[] = " раз(а). Завершение работы.\n";
    
    write(STDOUT_FILENO, msg1, sizeof(msg1) - 1);
    write_number(STDOUT_FILENO, beep_count);
    write(STDOUT_FILENO, msg2, sizeof(msg2) - 1);
    
    signal(SIGQUIT, SIG_DFL);
    raise(SIGQUIT);
}

int main(void) {
    struct sigaction sa_int, sa_quit;
    
    sa_int.sa_handler = sigint_handler;
    sigemptyset(&sa_int.sa_mask);
    sa_int.sa_flags = 0;
    if (sigaction(SIGINT, &sa_int, NULL) == -1) {
        perror("sigaction SIGINT");
        return 1;
    }
    
    sa_quit.sa_handler = sigquit_handler;
    sigemptyset(&sa_quit.sa_mask);
    sa_quit.sa_flags = 0;
    if (sigaction(SIGQUIT, &sa_quit, NULL) == -1) {
        perror("sigaction SIGQUIT");
        return 1;
    }
    
    while (1) {
        pause(); 
    }
    
    return 0; 
}