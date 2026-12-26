// SPDX-License-Identifier: MIT
//
// The only QML of the program. There is nothing to see here: src/host/screen draws the app over
// this window. This file only passes touches on.
//
// From AYastrebov's sensus-apps (MIT). QtQuick 2.0 is what the unit's Qt 5.1 has.
import QtQuick 2.0

Item {
    id: plane
    width: 768
    height: 1024

    // The place of the tile on the screen, set by src/host/window/tile_window.cpp. Touches outside
    // of it are not ours.
    property int placeX: 0
    property int placeY: 0
    property int placeWidth: 0
    property int placeHeight: 0

    // kind: 0 released, 1 pressed, 2 moved, 3 taken away by the system; the same as TOUCH_... in
    // src/abi/engine_api.h. x and y count from the corner of the screen.
    signal touched(int kind, int x, int y)

    MouseArea {
        x: plane.placeX
        y: plane.placeY
        width: plane.placeWidth
        height: plane.placeHeight
        onPressed: plane.touched(1, plane.placeX + mouse.x, plane.placeY + mouse.y)
        onPositionChanged: plane.touched(2, plane.placeX + mouse.x, plane.placeY + mouse.y)
        onReleased: plane.touched(0, plane.placeX + mouse.x, plane.placeY + mouse.y)
        onCanceled: plane.touched(3, 0, 0)
    }
}
