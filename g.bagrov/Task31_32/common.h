#ifndef TASK_COMMON_H
#define TASK_COMMON_H

#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif
#ifndef __EXTENSIONS__
#define __EXTENSIONS__ 1
#endif
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_CLIENTS 128
#define IO_BLOCK 4096

int make_address(const char *path, struct sockaddr_un *address);
int write_all(int fd, const void *data, size_t length);
int nonblocking(int fd);
int create_listener(const char *path);
/* Accept at most 16 connections per pass, preserving fairness. */
int accept_clients(int listener, int clients[], int (*configure)(int));
/* Read at most one block: 1=progress, 0=not ready, -1=closed, -2=output error. */
int receive_upper(int fd);
void close_clients(int clients[]);
int ignore_sigpipe(void);

#endif
