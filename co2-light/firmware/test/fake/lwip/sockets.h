#pragma once
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#define setsockopt fake_setsockopt
int fake_setsockopt(int fd, int level, int name, const void *v, unsigned n);
