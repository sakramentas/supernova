// SPDX-License-Identifier: MIT
//
// The app's side of the head unit's HMI, the program that draws the home screen and decides which
// app is seen where. The unit's IVIExtension.dll carries the messages between the two.
//
// When the place of a tile changes, HMI and app talk in a fixed order:
//
//   HMI  signal notifyWillSetWidgetState
//   app  hmi_accept_change()
//   HMI  moves the tile; hmi_layout() tells the new place from now on
//   HMI  signal notifyDidSetWidgetState
//   app  hmi_finish_change()
//
// The HMI waits for both answers. The first signal also comes for a mere swipe that changes
// nothing in the end. tile_window.cpp has the app's part in it.
//
// The app itself only asks for the full screen, with host_request_full_screen of host.h, which is
// implemented here too.
//
// GUI thread only.
#pragma once

#include "host/qt51.h"

// Layout.state
enum TileState { TILE_CLOSED = 2, TILE_OPEN = 3, TILE_FULL_SCREEN = 4 };

// Loads IVIExtension.dll and introduces the app to the HMI. Returns false on a system that has no
// such library; then none of the functions below may be called, except hmi_is_available.
bool hmi_connect();
bool hmi_is_available();

// The object that sends the two signals. Belongs to this module.
QObject *hmi_signal_source();

// Where the HMI wants the tile to be now.
Layout hmi_layout();

// The answers to the two signals.
void hmi_accept_change();
void hmi_finish_change();

// The closed tile shows a name and a picture that the app hands over. The unit would draw them
// over the open app too, so there they have to be cleared: closed = false.
void hmi_describe_tile(bool closed);
