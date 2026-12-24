#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <ctype.h>
#include <fcntl.h>
#include <signal.h>
#include <errno.h>
#include <sys/ioctl.h>
#include <sys/filio.h>
#include <sys/socket.h>
#include <sys/un.h>

#define SOCK_PATH    "/tmp/task302.sock"
#define MAX_CLIENTS  64

static int  sfd = -1;
static int  clients[MAX_CLIENTS];
static int  nclients = 0;
static int  wake_pipe[2];

static void wake_main_loop(void)
{
    int saved = errno;
    write(wake_pipe[1], "x", 1);
    errno = saved;
}

static void sigio_handler(int sig)  { (void)sig; wake_main_loop(); }
static void sigalrm_handler(int sig){ (void)sig; wake_main_loop(); }

static void on_term(int sig)
{
    (void)sig;
    for (int i = 0; i < nclients; i++) close(clients[i]);
    if (sfd >= 0) close(sfd);
    unlink(SOCK_PATH);
    _exit(0);
}

static int set_async(int fd)
{
    int flags = fcntl(fd, F_GETFL);
    if (flags < 0) { perror("F_GETFL"); return -1; }
    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0) {
        perror("F_SETFL O_NONBLOCK"); return -1;
    }

    int on = 1;
    if (ioctl(fd, FIOASYNC, &on) < 0) {
        perror("ioctl FIOASYNC"); return -1;
    }
    if (fcntl(fd, F_SETOWN, getpid()) < 0) {
        perror("F_SETOWN"); return -1;
    }
    return 0;
}

int main(void)
{
    unlink(SOCK_PATH);

    if (pipe(wake_pipe) < 0) { perror("pipe"); return 1; }
    fcntl(wake_pipe[1], F_SETFL, O_NONBLOCK);
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;

    sa.sa_handler = sigio_handler;
    if (sigaction(SIGIO, &sa, NULL) < 0) { perror("sigaction SIGIO"); return 1; }

    sa.sa_handler = sigalrm_handler;
    if (sigaction(SIGALRM, &sa, NULL) < 0) { perror("sigaction SIGALRM"); return 1; }

    sa.sa_flags = 0;
    sa.sa_handler = on_term;
    sigaction(SIGINT,  &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    sfd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (sfd < 0) { perror("socket"); return 1; }

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCK_PATH, sizeof(addr.sun_path) - 1);

    if (bind(sfd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind"); return 1;
    }
    if (listen(sfd, 16) < 0) { perror("listen"); return 1; }

    if (set_async(sfd) < 0) {
        fprintf(stderr, "set_async failed\n");
        return 1;
    }

    alarm(1);

    fprintf(stderr, "server32: listening on %s (pid=%d)\n",
            SOCK_PATH, (int)getpid());

    for (;;) {
        char tmp[64];
        read(wake_pipe[0], tmp, sizeof(tmp));

        for (;;) {
            int cfd = accept(sfd, NULL, NULL);
            if (cfd < 0) {
                if (errno == EAGAIN || errno == EWOULDBLOCK) break;
                perror("accept");
                break;
            }
            if (nclients < MAX_CLIENTS && set_async(cfd) == 0) {
                clients[nclients++] = cfd;
            } else {
                close(cfd);
            }
        }

        for (int i = 0; i < nclients; i++) {
            char buf[256];
            ssize_t n;
            while ((n = read(clients[i], buf, sizeof(buf))) > 0) {
                for (ssize_t j = 0; j < n; j++)
                    buf[j] = (char)toupper((unsigned char)buf[j]);
                write(STDOUT_FILENO, buf, n);
            }
            if (n == 0 ||
                (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK)) {
                close(clients[i]);
                clients[i] = clients[--nclients];
                i--;
            }
        }

        alarm(1);
    }
}
