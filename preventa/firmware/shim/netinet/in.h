#pragma once
#include <sys/socket.h>
enum { INADDR_LOOPBACK = 0x7f000001 };
struct sockaddr_in { int sin_family; unsigned short sin_port; struct { unsigned s_addr; } sin_addr; };
static inline unsigned short htons(int v) { return v; }
static inline unsigned htonl(unsigned v) { return v; }
