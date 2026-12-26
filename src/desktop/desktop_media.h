// SPDX-License-Identifier: MIT
//
// Runs the media player of src/media in a thread of its own, as the host on the head unit does.
// All functions may be called on any other thread, but only one may call desktop_media_frame().
#pragma once

#include "abi/media_api.h"
#include "desktop/settings.h"

// To be called once, before the functions below. The player itself starts with the first video.
void desktop_media_start(const Settings &settings);

void desktop_media_open(const char *url, const char *headers, int serial);
// command: MEDIA_PLAY and its relatives.
void desktop_media_command(int command, int value);

MediaState desktop_media_state();

// The picture that is on the screen now, or 0. It stays valid until the next call.
const MediaFrame *desktop_media_frame();
