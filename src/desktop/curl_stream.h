// SPDX-License-Identifier: MIT
//
// The network for the media player: requests whose answers are read while they arrive. Every
// request is a curl of its own with a thread that listens to it.
//
// Other than on the head unit, an answer is kept in memory as a whole however slowly the player
// reads it, and any port may be used.
#pragma once

#include "abi/media_api.h"

// Sets the functions stream_... of the host. on_wait is called whenever the player waits, or
// looks whether something has arrived. log_requests: writes every request to the log.
void set_stream_functions(MediaHost *host, void (*on_wait)(), bool log_requests);
