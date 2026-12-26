/* SPDX-License-Identifier: MIT
 *
 * The page that is shown when a page did not come. It says in plain words what happened and has a
 * line in small print with everything that is needed to find out why: in a car there is no other
 * way to look, so a photo of this page has to be a complete report.
 *
 * The line reads, for example:
 *
 *   0.6.0 | step 3 error -10060 | car 111 answer 0 | rule 0 / -99 | sockets 0 | name 0, 2 addresses
 * | tried 2: 10060
 *
 *   step       how far the request came: STEP_... in http/request.h
 *   error      why it ended there: HttpRequest.error
 *   car        what the unit said when it was asked for the way to the host; answer: whether it
 * lets us out; rule: the firewall, for this program and for all; sockets, name, addresses, tried:
 * Winsock. These are the members of NetTrace (net/net.h), in this order.
 *
 * docs/contributing/troubleshooting.md explains every number to people who report a problem. Keep
 * the two together when something changes here.
 */
#pragma once

#include "host/http/request.h"
#include "host/net/net.h"

enum { ERROR_PAGE_SIZE = 4096 };

/* Writes the page for a request without an answer. Returns its length. */
unsigned error_page_write(const HttpRequest *request, const NetTrace *trace,
                          char page[ERROR_PAGE_SIZE]);
