/* SPDX-License-Identifier: MIT
 *
 * TLS 1.2 with BearSSL.
 *
 * The program believes the certificate authorities in roots.c and nobody else; the unit's own
 * list is not used. A certificate that cannot be verified ends the connection, and there is no way
 * around that.
 */
#include "host/net/tls.h"

#include "host/net/winsock.h"
#include "host/system/library.h"

/* roots.c, written by tools/build/make-trust-anchors.py */
extern const br_x509_trust_anchor net_roots[];
extern const unsigned net_roots_n;

/* ---- the unit's clock and its random numbers ---- */

int net_utc_clock(unsigned short time[8]) {
  static void (*get_system_time)(unsigned short *);
  if (!get_system_time) {
    static const LibraryFunction functions[] = {{&get_system_time, L"GetSystemTime"}};
    LIBRARY_LOAD(L"net", L"coredll.dll", functions);
  }
  if (!get_system_time) {
    return 0;
  }
  get_system_time(time);
  return 1;
}

static int random_bytes(BYTE *bytes, unsigned count) {
  static BOOL (*generate)(DWORD, BYTE *);
  if (!generate) {
    static const LibraryFunction functions[] = {{&generate, L"CeGenRandom"}};
    LIBRARY_LOAD(L"net", L"coredll.dll", functions);
  }
  return generate && generate(count, bytes);
}

/* The number of days since the first of January of the year 0, as BearSSL counts them. */
static unsigned days_since_year_0(unsigned year, unsigned month, unsigned day) {
  static const unsigned short days_before[12] = {0,   31,  59,  90,  120, 151,
                                                 181, 212, 243, 273, 304, 334};
  int is_leap_year = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
  unsigned last = year - 1;
  unsigned leap_days = last / 4 - last / 100 + last / 400 + 1; /* the year 0 had one as well */
  if (is_leap_year && month > 2) {
    leap_days++;
  }
  return year * 365 + leap_days + days_before[month - 1] + day - 1;
}

/* ---- the socket below it ---- */

void tls_allow_silence(NetConnection *connection, unsigned seconds) {
  connection->wire.give_up_at = GetTickCount() + seconds * 1000;
}

static int wait_for_wire(TlsWire *wire, int for_writing) {
  int left_ms = (int)(wire->give_up_at - GetTickCount());
  SocketState state = SOCKET_TIMED_OUT;
  if (left_ms > 0) {
    state = winsock_wait(wire->socket, for_writing, left_ms / 1000 + 1);
  }
  if (state == SOCKET_TIMED_OUT) {
    wire->timed_out = 1;
  }
  return state == SOCKET_READY;
}

/* For BearSSL: these return the number of bytes, or -1 for the end and for errors. */
static int read_wire(void *context, unsigned char *bytes, size_t count) {
  TlsWire *wire = context;
  while (wait_for_wire(wire, 0)) {
    int received = winsock.recv(wire->socket, (char *)bytes, (int)count, 0);
    if (received > 0) {
      return received;
    }
    if (received == 0 || winsock.last_error() != WSA_WOULD_BLOCK) {
      return -1;
    }
  }
  return -1;
}

static int write_wire(void *context, const unsigned char *bytes, size_t count) {
  TlsWire *wire = context;
  while (wait_for_wire(wire, 1)) {
    int sent = winsock.send(wire->socket, (const char *)bytes, (int)count, 0);
    if (sent > 0) {
      return sent;
    }
    if (winsock.last_error() != WSA_WOULD_BLOCK) {
      return -1;
    }
  }
  return -1;
}

/* ---- sessions: a server that was visited lately lets us in with half the greeting, without a
 * certificate and without an exchange of keys ---- */

enum { SESSIONS = 8 };

static struct {
  char host[TLS_HOST_CAPACITY];
  br_ssl_session_parameters parameters;
  DWORD used_at; /* 0: this place is free */
} sessions[SESSIONS];

static int same_text(const char *a, const char *b) {
  while (*a && *a == *b) {
    a++;
    b++;
  }
  return *a == *b;
}

/* Returns the place of the session with this server, or -1. */
static int find_session(const char *host) {
  for (int i = 0; i < SESSIONS; i++) {
    if (sessions[i].used_at && same_text(sessions[i].host, host)) {
      return i;
    }
  }
  return -1;
}

/* A free place, or the one that was not used for the longest time. */
static int find_place_for_session(void) {
  int oldest = 0;
  for (int i = 0; i < SESSIONS; i++) {
    if (!sessions[i].used_at) {
      return i;
    }
    if ((int)(sessions[i].used_at - sessions[oldest].used_at) < 0) {
      oldest = i;
    }
  }
  return oldest;
}

void tls_remember_session(NetConnection *connection) {
  int place = find_session(connection->host);
  if (place < 0) {
    place = find_place_for_session();
  }
  memcpy(sessions[place].host, connection->host, sizeof connection->host);
  br_ssl_engine_get_session_parameters(&connection->client.eng, &sessions[place].parameters);
  sessions[place].used_at = GetTickCount() | 1; /* never 0 */
}

/* ---- opening and closing ---- */

/* Copies the name as far as there is room. Returns 1 if all of it fits. */
static int copy_host(char to[TLS_HOST_CAPACITY], const char *host) {
  int length = 0;
  while (host[length] && length < TLS_HOST_CAPACITY - 1) {
    to[length] = host[length];
    length++;
  }
  to[length] = 0;
  return host[length] == 0;
}

static NetConnection *fail_to_open(int socket, int *error, int reason) {
  winsock.close((unsigned)socket);
  *error = reason;
  return 0;
}

NetConnection *net_tls_open(int socket, const char *host, int *error) {
  BYTE seed[32] = {0};
  unsigned short time[8];
  if (!random_bytes(seed, sizeof seed)) {
    return fail_to_open(socket, error, NET_ERROR_NO_RANDOM);
  }
  if (!net_utc_clock(time) || time[1] < 1 || time[1] > 12) {
    return fail_to_open(socket, error, NET_ERROR_NO_CLOCK);
  }
  NetConnection *connection = ihu_alloc(sizeof *connection);
  if (!connection) {
    return fail_to_open(socket, error, NET_ERROR_NO_MEMORY);
  }
  *error = 0;
  connection->wire.socket = (unsigned)socket;
  int has_whole_name = copy_host(connection->host, host);

  br_ssl_client_context *client = &connection->client;
  unsigned days = days_since_year_0(time[0], time[1], time[3]);
  unsigned seconds = time[4] * 3600u + time[5] * 60u + time[6];
  br_ssl_client_init_full(client, &connection->certificates, net_roots, net_roots_n);
  br_x509_minimal_set_time(&connection->certificates, days, seconds);
  br_ssl_engine_set_versions(&client->eng, BR_TLS12, BR_TLS12);
  br_ssl_engine_set_buffer(&client->eng, connection->records, sizeof connection->records, 1);
  br_ssl_engine_inject_entropy(&client->eng, seed, sizeof seed);

  int session = has_whole_name ? find_session(connection->host) : -1;
  if (session >= 0) {
    br_ssl_engine_set_session_parameters(&client->eng, &sessions[session].parameters);
  }
  br_ssl_client_reset(client, host, session >= 0);
  br_sslio_init(&connection->stream, &client->eng, read_wire, &connection->wire, write_wire,
                &connection->wire);
  return connection;
}

void net_tls_close(NetConnection *connection) {
  if (!connection) {
    return;
  }
  winsock.close(connection->wire.socket);
  ihu_free(connection);
}
