/* SPDX-License-Identifier: MIT
 *
 * Whose sound does the car play?
 *
 * The unit plays one source at a time: the radio, a phone or an app. An app that plays without
 * asking is not heard; the radio goes on. So before anything is played the unit is asked for its
 * sound. It can take it back at any time, for the radio or for a call, and return it later.
 *
 * All functions are for one thread, the sound thread of audio.c.
 */
#pragma once

/* Any device of Windows CE, for a unit that cannot be asked */
#define CAR_SOUND_ANY_DEVICE 0xFFFFFFFFu

/* Asks for the car's sound, which may take a second. Returns the number of the device to play on.
 * If the unit says no, that is any device: nobody may hear it, but the film goes on. */
unsigned car_sound_request(void);

/* 1 if the unit has taken away what it had given. Whoever plays has to stop then and to call
 * car_sound_give_back. */
int car_sound_was_taken(void);

/* 1, once, if the unit has given it back by itself after that. */
int car_sound_was_returned(void);

/* Tells the unit that nothing is played any more. */
void car_sound_give_back(void);
