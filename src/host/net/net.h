/* SPDX-License-Identifier: MIT
 *
 * HTTPS on the head unit. The way of a request, one step after the other:
 *
 *   net_request_host     GUI thread   asks the unit for a way out to one server
 *   net_request_result   net thread   waits for the answer; a unit may never give one
 *   net_firewall_open    net thread   adds a rule that lets the program out
 *   net_connect          net thread   looks up the address and connects
 *   net_tls_open         net thread   makes the connection a safe one
 *   net_exchange or net_stream        sends requests, as many as the server allows
 *   net_tls_close, net_firewall_close, net_release_host
 *
 * docs/architecture/networking.md tells the whole story. What the unit wants was learnt from
 * aaayd's SPAppstore, docs/network-requirements.md (car evidence there); this code is written
 * anew.
 *
 * Only the two functions that say so are for the GUI thread. All others may be called on any
 * thread, but by one at a time: they share the socket library, the firewall rule and the unit's
 * answer.
 */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* ---- the unit's permission. GUI thread ---- */

/* Asks the unit to open its way out to this server, port 443. It does so for one server at a
 * time, so release the last one first. Returns 1 if the unit took the request; its answer comes
 * later, see net_request_result. */
int net_request_host(const char *host);

/* Gives the way back. */
void net_release_host(void);

/* ---- the rest, one thread at a time ---- */

/* The unit's answer to the last net_request_host: -1 none yet, 0 granted, otherwise its
 * refusal. */
int net_request_result(void);

/* Adds rules to the firewall that let TCP to port 443 and UDP to port 53 (names) out, for this
 * program, or for all programs of the unit. They hold until net_firewall_close or the end of the
 * program. Returns 0, or an error of the firewall or of ours (below 0). */
int net_firewall_open(int for_all_programs);
void net_firewall_close(void);

typedef struct NetRoute {
  unsigned address; /* the last one that was tried, in network byte order */
  int found;        /* how many addresses the server has */
  int tried;
} NetRoute;

/* Looks up a server and connects to its port 443. Returns a socket, or an error as a negative
 * number: one of Winsock's (10000 and more), NET_ERROR_NO_SOCKETS or NET_ERROR_LOOKUP_TIMEOUT. */
int net_connect(const char *host, NetRoute *route);

enum {
  NET_ERROR_NO_SOCKETS = 1,
  NET_ERROR_LOOKUP_TIMEOUT, /* the lookup took more than ten seconds */
};

/* What each step of the last way out said, for the page that tells of a failure: a photo of that
 * page has to be enough to find the cause. */
typedef struct NetTrace {
  /* net_request_host: three digits, 1 or 0 each, for "listens to the answer", "takes the request"
   * and "starts". -1: the unit has no such library. */
  int asked;
  int answer; /* net_request_result */
  /* net_firewall_open for this program, and for all. NET_UNTRIED: was not needed. */
  int own, all;
  int sockets; /* 0, or why there are none */
  int lookup;  /* Winsock's error, or 0 */
  int found, tried;
  int connect; /* Winsock's error for the last address, or 0 */
} NetTrace;

enum { NET_UNTRIED = -99 };

/* asked, sockets, lookup, found, tried and connect are filled in here; answer, own and all by the
 * caller, who knows what was tried. */
extern NetTrace net_trace;

/* A safe connection. It stays open for many requests, as long as the server keeps it. */
typedef struct NetConnection NetConnection;

/* Takes over the socket. Nothing is sent yet, the greeting goes out with the first request.
 * Returns 0 and an error if it is not possible; the socket is closed then. */
NetConnection *net_tls_open(int socket, const char *host, int *error);

/* Closes the socket too. 0 is allowed. */
void net_tls_close(NetConnection *connection);

/* Sends one request and collects the answer until is_complete says that all is there, or the
 * server ends. is_complete gets all bytes so far, with a 0 behind them.
 *
 * *answer comes from ihu_alloc and belongs to the caller, also after an error; it is 0 only if
 * there was no memory at all. An answer longer than about max_bytes ends with
 * NET_ERROR_NO_MEMORY. silence_s: so many seconds without a single byte are too many; a long
 * answer over a weak signal may take as long as it wants.
 *
 * Returns 0, an error of BearSSL (bearssl_ssl.h, bearssl_x509.h) or NET_ERROR_... below. 31
 * (BR_ERR_IO) together with some bytes: the server closed the connection without the goodbye
 * that TLS wants. */
int net_exchange(NetConnection *connection, const char *request, unsigned request_bytes,
                 unsigned silence_s, unsigned max_bytes,
                 int (*is_complete)(char *answer, unsigned bytes, void *arg), void *arg,
                 char **answer, unsigned *answer_bytes);

/* The same for long answers, which are handed on in small portions. take returns 0 to get more, 1
 * when that was all, 2 to stop. Returns NET_ERROR_CLOSED if the server ends before take is
 * satisfied, and NET_ERROR_STOPPED after a 2. */
int net_stream(NetConnection *connection, const char *request, unsigned request_bytes,
               unsigned silence_s, int (*take)(void *arg, const char *bytes, unsigned count),
               void *arg);

enum {
  NET_ERROR_NO_RANDOM = 1001,
  NET_ERROR_NO_CLOCK,
  NET_ERROR_TIMEOUT,
  NET_ERROR_NO_MEMORY,
  NET_ERROR_STOPPED,
  NET_ERROR_CLOSED,
};

/* ---- any thread ---- */

/* The unit's clock in UTC: year, month, day of the week, day, hour, minute, second,
 * millisecond. Returns 0 if it cannot be read; time then stays as it is. */
int net_utc_clock(unsigned short time[8]);

#ifdef __cplusplus
}
#endif
