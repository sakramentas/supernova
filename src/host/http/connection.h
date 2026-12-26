/* SPDX-License-Identifier: MIT
 *
 * The one connection to the internet.
 *
 * The head unit opens its way out for one host at a time, so there is never more than one
 * connection. It stays open for a while after an answer: most of a page comes from few hosts, and
 * the greeting of TLS takes longer than most answers.
 *
 * The connection belongs to the worker thread while a request is being carried out and to the GUI
 * thread otherwise. Therefore nothing here needs a lock.
 */
#pragma once

#include "host/net/net.h"

/* ---- The GUI thread, while no request is being carried out ---- */

/* Whether the connection is, or can be, used for this host. */
int connection_leads_to(const char *host);

/* Gives up the present host and asks the unit for the way to another one. */
void connection_switch_to(const char *host);

/* Closes everything and tells the unit that we are done with the host. */
void connection_drop(void);

/* The same, if it has not been used for some seconds. */
void connection_drop_if_idle(void);

/* Must be called when a request has ended: tells the unit if the worker has given up. */
void connection_after_request(void);

/* ---- The worker thread ---- */

/* The host of connection_switch_to. */
const char *connection_host(void);

/* The open connection, or 0. */
NetConnection *connection_tls(void);

/* Opens the connection. Returns 0 or the error, with the step (STEP_... in request.h) that
 * failed. */
int connection_open(int *failed_step);

/* Closes the connection. The unit still lets us out to the host. */
void connection_close(void);

/* Closes the connection and our side of the firewall too: the next request begins anew. */
void connection_give_up(void);

/* Must be called at the end of a request. */
void connection_used(void);
