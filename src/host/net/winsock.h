/* SPDX-License-Identifier: MIT
 *
 * The sockets of Windows CE, WS2.dll, found by name while the program runs. Only for the files in
 * this folder.
 */
#pragma once

#include <ihu/ihu.h>

typedef struct SocketAddress {
  short family;
  unsigned short port; /* in network byte order, like the address */
  unsigned address;
  char zero[8];
} SocketAddress;

typedef struct HostEntry {
  char *name;
  char **aliases;
  short type;
  short address_bytes;
  char **addresses;
} HostEntry;

typedef struct SocketSet {
  unsigned count;
  unsigned sockets[64];
} SocketSet;

typedef struct WaitTime {
  int seconds;
  int microseconds;
} WaitTime;

typedef struct Winsock {
  int (*startup)(unsigned short version, void *data);
  int (*last_error)(void);
  unsigned (*socket)(int family, int type, int protocol);
  int (*connect)(unsigned socket, const SocketAddress *, int size);
  int (*ioctl)(unsigned socket, int command, unsigned *value);
  int (*close)(unsigned socket);
  int (*select)(int, SocketSet *readable, SocketSet *writable, SocketSet *failed, const WaitTime *);
  int (*send)(unsigned socket, const char *bytes, int count, int flags);
  int (*recv)(unsigned socket, char *bytes, int count, int flags);
  int (*getsockopt)(unsigned socket, int level, int option, void *value, int *size);
  HostEntry *(*gethostbyname)(const char *name);
} Winsock;

/* Valid once winsock_start has returned 1 */
extern Winsock winsock;

/* The errors that we look at or give ourselves, with Microsoft's numbers */
enum {
  WSA_ACCESS_DENIED = 10013, /* WSAEACCES: this is how the firewall refuses */
  WSA_WOULD_BLOCK = 10035,
  WSA_TIMED_OUT = 10060,
  WSA_CONNECTION_REFUSED = 10061,
  WSA_HOST_NOT_FOUND = 11001,
};

#define INVALID_SOCKET (~0u)

/* Loads and starts the library. Returns 0 if that fails; then net_trace.sockets says why, and
 * another call tries again. */
int winsock_start(void);

typedef enum { SOCKET_FAILED = -1, SOCKET_TIMED_OUT = 0, SOCKET_READY = 1 } SocketState;

/* Waits until something can be read from the socket, or written to it. */
SocketState winsock_wait(unsigned socket, int for_writing, int seconds);
