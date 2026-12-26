/* SPDX-License-Identifier: MIT
 *
 * Carries out one request over the connection (connection.h): writes it, reads the answer, and
 * tries once more when a connection that was open for long turns out to be closed.
 */
#pragma once

#include "host/http/request.h"

/* The worker thread. Fills in the part of the request that is about the answer. The bytes of a
 * video go to its stream, and of the answer only `response_size`, `error` and `failed_step` are
 * set. */
void http_client_run(HttpRequest *request);
