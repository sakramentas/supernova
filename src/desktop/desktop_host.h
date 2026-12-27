// SPDX-License-Identifier: MIT
//
// The host of the page engine on this computer: what src/host is on the head unit. It opens
// pages, answers the engine's requests, and runs the engine for as long as a step of the script
// says. There is no window; the screen is a buffer from which screenshots are made.
#pragma once

#include <string>

#include "abi/engine_api.h"
#include "desktop/settings.h"

// The screen of the head unit. An open tile gets only a part of its height.
enum { SCREEN_WIDTH = 748, SCREEN_HEIGHT = 856 };

// Starts the engine. To be called once; the settings have to stay where they are. Returns false
// after a message when a file is missing.
bool desktop_host_start(const Settings &settings);

const EngineApi *desktop_engine();

// Opens an address as if a person had typed it. The page comes during the next run.
void desktop_host_open(const std::string &url);

// Lets the engine and the page work for this time: timers, answers from the network, painting.
void desktop_host_run(int ms);

// A finger comes down in this time from now, whether the engine is busy or not, and is lifted at
// once. Returns how many milliseconds it had to wait for the engine.
int desktop_host_press_while_working(int x, int y, int after_ms);

// The app leaves the screen and comes back.
void desktop_host_hide_and_show();

// The page as it was painted last, RGB565; SCREEN_WIDTH pixels in a line.
const unsigned short *desktop_screen();
// The height of the engine's place on the screen, SCREEN_HEIGHT or less.
int desktop_screen_height();

// Whether pictures of a video may be shown: the car is parked, or a person has said so.
bool desktop_video_is_allowed();
