/* SPDX-License-Identifier: MIT
 *
 * Formatted lines for the host's log.
 */
#pragma once

#include "abi/engine_api.h"

/* Like printf. Lines longer than about 600 bytes are cut. */
void log_line(const EngineHost &host, const char *format, ...)
    __attribute__((format(printf, 2, 3)));
