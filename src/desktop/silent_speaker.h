// SPDX-License-Identifier: MIT
//
// The loudspeaker of the desktop program. It makes no sound, but it takes the samples at the
// right speed, so that the player's clock runs as it does on the head unit, and it can write what
// would have been heard into a file.
#pragma once

#include <string>

#include "abi/media_api.h"

// Sets the functions audio_... of the host and starts the thread that plays.
void set_speaker_functions(MediaHost *host);

// Writes everything that was played since the program began as a WAV file. Returns false when
// that is not possible.
bool save_played_sound(const std::string &path);
