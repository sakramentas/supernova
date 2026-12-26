/* SPDX-License-Identifier: MIT
 *
 * Unpacks gzip data, as it comes from web servers.
 */
#pragma once

#include "abi/engine_api.h"

/* Returns the unpacked data in memory from host.alloc, or nullptr if the data is damaged or too
 * large. The caller releases it. */
void *gunzip(const EngineHost &host, const void *data, unsigned size, unsigned *unpacked_size);
