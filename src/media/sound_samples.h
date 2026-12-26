// SPDX-License-Identifier: MIT
//
// Brings decoded sound into the one form that the host takes.
#pragma once

#include <vector>

#include "media/ffmpeg_pointers.h"

// Appends the sound of a frame, whatever its format and its number of channels, as 16 bits,
// stereo, interleaved. The rate stays as it is.
void append_as_stereo16(const AVFrame &frame, std::vector<short> *samples);
