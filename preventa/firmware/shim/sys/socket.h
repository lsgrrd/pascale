#pragma once
#include <stddef.h>
#include <stdint.h>
#include <unistd.h>
#include <sys/time.h>
#include <poll.h>
typedef unsigned socklen_t;
struct sockaddr { int family; };
struct addrinfo { int ai_family, ai_socktype; sockaddr *ai_addr; socklen_t ai_addrlen; };
enum { AF_INET = 2, SOCK_STREAM = 1, SOL_SOCKET = 1, SO_ERROR = 4, SO_REUSEADDR = 2, SO_RCVTIMEO = 20, MSG_NOSIGNAL = 0 };
static inline int socket(int, int, int) { return -1; }
static inline int connect(int, const sockaddr *, socklen_t) { return -1; }
static inline int bind(int, const sockaddr *, socklen_t) { return -1; }
static inline int listen(int, int) { return -1; }
static inline int accept(int, void *, void *) { return -1; }
static inline int setsockopt(int, int, int, const void *, socklen_t) { return -1; }
static inline int getsockopt(int, int, int, void *, socklen_t *) { return -1; }
static inline ssize_t send(int, const void *, size_t, int) { return -1; }
static inline ssize_t recv(int, void *, size_t, int) { return -1; }
static inline int getaddrinfo(const char *, const char *, const addrinfo *, addrinfo **) { return -1; }
static inline void freeaddrinfo(addrinfo *) {}
