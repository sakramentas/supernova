// SPDX-License-Identifier: MIT
//
// The entrance to the player: the table of functions that the host gets.
#include "abi/media_api.h"
#include "media/ffmpeg_setup.h"
#include "media/host_access.h"
#include "media/player.h"

// Made by media_init() and never destroyed: the player's thread runs as long as the program.
static Player *player;

static const MediaApi API = {
    [](int use_neon) { set_up_ffmpeg(use_neon); },
    [](const char *url, const char *headers, int serial) { player->open(url, headers, serial); },
    [](int command, int value) { player->command(command, value); },
    [] { return player->step(); },
    [](MediaState *state) { player->get_state(state); },
    [] { return player->current_frame(); },
};

extern "C" const MediaApi *media_init(const MediaHost *media_host) {
  host = media_host;
  if (!player) {
    player = new Player;
  }
  return &API;
}

#ifdef __arm__
// On the head unit the player is a program of its own, like the engine. src/platform/syscalls.c
// starts both by the name engine_init(), and hands on what it got from the host as it is.
struct EngineApi;
struct EngineHost;

extern "C" const EngineApi *engine_init(const EngineHost *engine_host) {
  return (const EngineApi *)media_init((const MediaHost *)engine_host);
}
#endif
