/* SPDX-License-Identifier: MIT
 *
 * What the files of this folder share about a TLS connection; net.h has its functions.
 */
#pragma once

/* In this order: bearssl.h brings a NULL of its own. */
#include <ihu/ihu.h>
#include <bearssl.h>

#include "host/net/net.h"

/* The socket below a connection, and how long it may stay silent */
typedef struct TlsWire {
  unsigned socket;
  DWORD give_up_at;
  int timed_out;
} TlsWire;

enum { TLS_HOST_CAPACITY = 64 };

struct NetConnection {
  TlsWire wire;
  char host[TLS_HOST_CAPACITY]; /* cut off if it is longer */
  br_ssl_client_context client;
  br_x509_minimal_context certificates;
  br_sslio_context stream;
  unsigned char records[BR_SSL_BUFSIZE_BIDI];
};

/* From now on the other side may be silent for so long. */
void tls_allow_silence(NetConnection *connection, unsigned seconds);

/* Keeps the keys of this connection for the next one to the same server. To be called when the
 * first bytes of an answer have come: then the greeting is complete and was accepted. */
void tls_remember_session(NetConnection *connection);
