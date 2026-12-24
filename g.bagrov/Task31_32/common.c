#include "common.h"
#include <sys/stat.h>
#include <ctype.h>

int make_address(const char *path, struct sockaddr_un *address)
{
    size_t n = strlen(path);
    if (n == 0 || n >= sizeof address->sun_path) {
        errno = ENAMETOOLONG;
        return -1;
    }
    memset(address, 0, sizeof *address);
    address->sun_family = AF_UNIX;
    memcpy(address->sun_path, path, n + 1);
    return 0;
}

int write_all(int fd, const void *data, size_t length)
{
    const unsigned char *p = (const unsigned char *)data;
    while (length > 0) {
        ssize_t n = write(fd, p, length);
        if (n < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        if (n == 0) { errno = EIO; return -1; }
        p += n;
        length -= (size_t)n;
    }
    return 0;
}

int nonblocking(int fd)
{
    int flags = fcntl(fd, F_GETFL);
    if (flags == -1) return -1;
    return fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

int ignore_sigpipe(void)
{
    struct sigaction action;
    memset(&action, 0, sizeof action);
    action.sa_handler = SIG_IGN;
    sigemptyset(&action.sa_mask);
    return sigaction(SIGPIPE, &action, NULL);
}

int create_listener(const char *path)
{
    struct sockaddr_un address;
    int fd, saved;
    mode_t previous;
    if (make_address(path, &address) < 0) return -1;
    fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    /* Never unlink an existing endpoint: it may belong to a running server. */
    previous = umask(0077);
    if (bind(fd, (struct sockaddr *)&address, sizeof address) < 0) {
        saved = errno;
        umask(previous);
        close(fd);
        errno = saved;
        return -1;
    }
    umask(previous);
    if (nonblocking(fd) < 0 || listen(fd, 64) < 0) {
        saved = errno;
        close(fd);
        unlink(path);
        errno = saved;
        return -1;
    }
    return fd;
}

int accept_clients(int listener, int clients[], int (*configure)(int))
{
    int accepted = 0, attempt;
    for (attempt = 0; attempt < 16; ++attempt) {
        int i, fd = accept(listener, NULL, NULL);
        if (fd < 0) {
            if (errno == EINTR) continue;
            if (errno == EAGAIN || errno == EWOULDBLOCK) break;
            return -1;
        }
        ++accepted;
        for (i = 0; i < MAX_CLIENTS && clients[i] != -1; ++i) {}
        if (i == MAX_CLIENTS) {
            fprintf(stderr, "Client limit reached; connection rejected.\n");
            close(fd);
            continue;
        }
        if (nonblocking(fd) < 0 || (configure != NULL && configure(fd) < 0)) {
            int saved = errno;
            close(fd);
            errno = saved;
            return -1;
        }
        clients[i] = fd;
    }
    return accepted;
}

int receive_upper(int fd)
{
    unsigned char buffer[IO_BLOCK];
    ssize_t n = read(fd, buffer, sizeof buffer);
    size_t i;
    if (n < 0) {
        if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK) return 0;
        perror("read client");
        return -1;
    }
    if (n == 0) return -1;
    for (i = 0; i < (size_t)n; ++i)
        buffer[i] = (unsigned char)toupper(buffer[i]);
    if (write_all(STDOUT_FILENO, buffer, (size_t)n) < 0) return -2;
    return 1;
}

void close_clients(int clients[])
{
    int i;
    for (i = 0; i < MAX_CLIENTS; ++i)
        if (clients[i] != -1) close(clients[i]);
}
