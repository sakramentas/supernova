/* SPDX-License-Identifier: MIT
 *
 * The queue of all requests, for pages, their parts and videos.
 *
 * The head unit opens its way out for one host at a time, so requests are carried out one after
 * the other. The queue decides which one is next. What a page wanted that nobody looks at any more
 * is not fetched.
 */
#pragma once

#include "host/http/request.h"

/* ---- The engine's thread ---- */

/* Hands a request over. Returns 0 when there are too many; the request stays the caller's then. */
int requests_submit(HttpRequest *request);

/* A request that has been carried out, with its answer, or 0. It is the caller's now. */
HttpRequest *requests_take_answered(void);

/* The number of the present page, for HttpRequest.page_number. */
unsigned requests_page_number(void);

/* Another page is shown: what the old one still wants is given up. */
void requests_begin_page(void);

/* ---- The GUI thread ---- */

/* Must be called again and again: takes in new requests, hands over the answer to the last one and
 * starts the next one. may_begin 0: it does not start one now, because the unit has to be asked for
 * the way to a server and is busy with its screen. */
void requests_poll(int may_begin);
