/* SPDX-License-Identifier: MIT
 *
 * From the name of a server to a socket that is connected to it; see net.h.
 */
#include "host/net/net.h"

#include "host/host.h"
#include "host/net/winsock.h"

NetTrace net_trace;

enum {
  LOOKUP_LIMIT_MS = 10000,
  LOOKUP_PAUSE_MS = 20,
  CONNECT_LIMIT_S = 8,
  MAX_ADDRESSES = 8,
};

/* ---- looking up the name ---- */

/* gethostbyname may take minutes to say that there is no connection. So it has a thread of its
 * own that can be left behind. Who comes last frees the Lookup. */
typedef struct Lookup {
  char host[128];
  unsigned addresses[MAX_ADDRESSES];
  int found;
  int error;

  volatile enum { LOOKING, DONE, LEFT_BEHIND } state;
} Lookup;

static void look_up(Lookup *lookup) {
  const HostEntry *entry = winsock.gethostbyname(lookup->host);
  if (!entry || entry->address_bytes != 4) {
    lookup->error = winsock.last_error();
    if (!lookup->error) {
      lookup->error = WSA_HOST_NOT_FOUND;
    }
    return;
  }
  while (lookup->found < MAX_ADDRESSES && entry->addresses[lookup->found]) {
    memcpy(&lookup->addresses[lookup->found], entry->addresses[lookup->found], 4);
    lookup->found++;
  }
}

static DWORD lookup_thread(void *arg) {
  Lookup *lookup = arg;
  look_up(lookup);
  if (__atomic_exchange_n(&lookup->state, DONE, __ATOMIC_ACQ_REL) == LEFT_BEHIND) {
    ihu_free(lookup);
  }
  return 0;
}

/* Returns 0 if the thread has been left behind and will free the lookup itself. */
static int wait_for_lookup(Lookup *lookup) {
  DWORD start = GetTickCount();
  while (__atomic_load_n(&lookup->state, __ATOMIC_ACQUIRE) == LOOKING) {
    if (GetTickCount() - start > LOOKUP_LIMIT_MS) {
      /* The thread may have finished just now; then the result is good after all. */
      return __atomic_exchange_n(&lookup->state, LEFT_BEHIND, __ATOMIC_ACQ_REL) == DONE;
    }
    Sleep(LOOKUP_PAUSE_MS);
  }
  return 1;
}

/* Returns 0 or an error. */
static int find_addresses(const char *host, unsigned addresses[MAX_ADDRESSES], int *found) {
  size_t length = strlen(host);
  Lookup *lookup = ihu_alloc(sizeof *lookup);
  if (!lookup) {
    return NET_ERROR_NO_MEMORY;
  }
  if (length >= sizeof lookup->host) {
    ihu_free(lookup);
    return WSA_HOST_NOT_FOUND;
  }
  memcpy(lookup->host, host, length);
  if (!host_thread_start(lookup_thread, lookup)) {
    ihu_free(lookup);
    return NET_ERROR_LOOKUP_TIMEOUT;
  }
  if (!wait_for_lookup(lookup)) {
    ihu_log(L"[net] the lookup does not end");
    return NET_ERROR_LOOKUP_TIMEOUT;
  }
  int error = lookup->error;
  *found = lookup->found;
  memcpy(addresses, lookup->addresses, sizeof lookup->addresses);
  ihu_free(lookup);
  return error;
}

/* ---- connecting ---- */

enum {
  AF_INET = 2,
  SOCK_STREAM = 1,
  IPPROTO_TCP = 6,
  SOL_SOCKET = 0xffff,
  SO_ERROR = 0x1007,
  FIONBIO = (int)0x8004667E, /* makes a socket return at once instead of waiting */
  PORT_443 = 0xBB01,         /* in network byte order */
};

/* Waits for a connection that has been begun. Returns 0 or an error. */
static int finish_connecting(unsigned socket) {
  SocketState state = winsock_wait(socket, 1, CONNECT_LIMIT_S);
  if (state == SOCKET_READY) {
    return 0;
  }
  if (state == SOCKET_TIMED_OUT) {
    return WSA_TIMED_OUT;
  }
  int error = 0;
  int size = sizeof error;
  if (winsock.getsockopt(socket, SOL_SOCKET, SO_ERROR, &error, &size) || !error) {
    return WSA_CONNECTION_REFUSED;
  }
  return error;
}

static int connect_socket(unsigned socket, unsigned address) {
  const SocketAddress target = {.family = AF_INET, .port = PORT_443, .address = address};
  unsigned yes = 1;
  winsock.ioctl(socket, FIONBIO, &yes);
  if (winsock.connect(socket, &target, sizeof target) == 0) {
    return 0;
  }
  int error = winsock.last_error();
  return error == WSA_WOULD_BLOCK ? finish_connecting(socket) : error;
}

int net_connect(const char *host, NetRoute *route) {
  unsigned addresses[MAX_ADDRESSES];
  route->address = 0;
  route->found = 0;
  route->tried = 0;
  if (!winsock_start()) {
    return -NET_ERROR_NO_SOCKETS;
  }
  int error = find_addresses(host, addresses, &route->found);
  net_trace.lookup = error;
  net_trace.found = route->found;
  net_trace.tried = 0;
  net_trace.connect = 0;
  if (error) {
    ihu_log(L"[net] no address: %d", error);
    return -error;
  }

  error = WSA_HOST_NOT_FOUND;
  int is_blocked = 0;
  /* All addresses, because the firewall may refuse one and let another through */
  for (int i = 0; i < route->found; i++) {
    unsigned socket = winsock.socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (socket == INVALID_SOCKET) {
      net_trace.connect = winsock.last_error();
      return -net_trace.connect;
    }
    route->address = addresses[i];
    route->tried++;
    error = connect_socket(socket, addresses[i]);
    ihu_log(L"[net] address %d of %d: %d", i + 1, route->found, error);
    net_trace.tried = route->tried;
    net_trace.connect = error;
    if (!error) {
      return (int)socket;
    }
    if (error == WSA_ACCESS_DENIED) {
      is_blocked = 1;
    }
    winsock.close(socket);
  }
  /* A refusal by the firewall tells more than what the last address did. */
  return is_blocked ? -WSA_ACCESS_DENIED : -error;
}
