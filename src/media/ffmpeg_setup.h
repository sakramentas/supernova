// SPDX-License-Identifier: MIT
//
// Settings of FFmpeg that hold for the whole program.
#pragma once

// Sends FFmpeg's error messages to the host's log and tells it which instructions the processor
// has. use_neon: the vector instructions may be used. To be called once, before anything else of
// FFmpeg.
void set_up_ffmpeg(bool use_neon);
