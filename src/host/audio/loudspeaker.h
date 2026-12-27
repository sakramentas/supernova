/* SPDX-License-Identifier: MIT
 *
 * The loudspeaker of the unit, through the waveOut functions of Windows CE.
 *
 * The device plays a queue of small blocks, one after the other. All functions are for one
 * thread, the sound thread of audio.c.
 */
#pragma once

/* All blocks together hold a quarter of a second. */
enum { LOUDSPEAKER_BLOCKS = 8, LOUDSPEAKER_BLOCK_SAMPLES = 1536 };

/* Opens a device of Windows CE for 16-bit stereo sound: the one with this number, or any that can
 * do it for CAR_SOUND_ANY_DEVICE (car_sound.h). Returns 0 if that is not possible. */
int loudspeaker_open(int rate, unsigned device_number);
int loudspeaker_is_open(void);

/* The rate it was opened with */
int loudspeaker_rate(void);

/* Stops at once, takes back what has not been heard and closes the device. */
void loudspeaker_close(void);

/* The same without closing it. Returns 0 if the device does not give all blocks back. */
int loudspeaker_discard(void);

/* The number of blocks that wait or are being played */
int loudspeaker_queued_blocks(void);

/* The most samples that a block should have at this rate */
unsigned loudspeaker_block_limit(void);

/* Where the samples of the next block go. There must be fewer than LOUDSPEAKER_BLOCKS queued. */
short *loudspeaker_next_block(void);

/* Queues that block. Returns 0 if the device refuses it. */
int loudspeaker_play(unsigned samples);

/* Takes back the blocks that have been played. Returns how many samples they had. */
unsigned loudspeaker_collect(void);

/* How many samples of the block that is being played have been heard, judging by the clock. The
 * device itself only tells when a whole block is over. */
unsigned loudspeaker_block_progress(void);

/* 1 if a block has not ended for three seconds: the device does not work. */
int loudspeaker_is_stuck(void);
