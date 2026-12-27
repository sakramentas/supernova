/* SPDX-License-Identifier: MIT
 *
 * The pictures of our apps in the unit's list of apps. The unit's installer writes them once. If
 * the power goes while the drive has not everything yet, a picture is gone or cut off, and the app
 * has a tile without an icon from then on.
 */
#pragma once

/* Writes each picture of the app that is missing or not whole. Pictures that are whole stay, also
 * if they are others. Returns how many it has written. */
int launcher_icons_repair(unsigned id, const void *png, unsigned size);

/* The same for the app that is running, with the picture from its folder. Any thread that may wait
 * for a drive. */
void launcher_icons_repair_own(void);
