#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <sys/socket.h>
#include <sys/un.h>

#define SOCK_PATH      "/tmp/task302.sock"
#define MAX_RETRY      50
#define RETRY_DELAY_US 100000

int main(int argc, char *argv[])
{
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCK_PATH, sizeof(addr.sun_path) - 1);

    int sfd = -1;
    int connected = 0;

    for (int i = 0; i < MAX_RETRY && !connected; i++) {
        sfd = socket(AF_UNIX, SOCK_STREAM, 0);
        if (sfd < 0) { perror("socket"); return 1; }

        if (connect(sfd, (struct sockaddr *)&addr, sizeof(addr)) == 0) {
            connected = 1;
        } else {
            if (i == MAX_RETRY - 1) {
                perror("connect (gave up)");
                fprintf(stderr, "client: path=%s\n", SOCK_PATH);
                close(sfd);
                return 1;
            }
            close(sfd);
            usleep(RETRY_DELAY_US);
        }
    }

    const char *msg = (argc > 1) ? argv[1]
                                 : "Hello from client! Mixed Case 123\n";
    write(sfd, msg, strlen(msg));

    close(sfd);
    return 0;
}
