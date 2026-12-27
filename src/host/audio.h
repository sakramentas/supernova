/* SPDX-License-Identifier: MIT
 *
 * The sound of videos, and the clock that everything in a video follows: the number of samples
 * that have left the loudspeaker. A sample is one pair of 16-bit values, left and right.
 *
 * Where nothing else is said, the functions are for one thread, the player's. Where there
 * is no device, or it stops working, the clock goes on without sound.
 */
#pragma once

/* Starts anew at sample 0, paused. rate is in samples per second. rate 0: no sound, only the
 * clock, at 48000 samples per second. */
void audio_open(int rate);

/* The number of samples that audio_write can take now. */
int audio_space(void);

/* Copies samples into the queue. The caller must not write more than audio_space() allows. */
void audio_write(const short *left_right, int samples);

/* 1 plays, 0 pauses. What has already been given to the device is still heard. */
void audio_run(int on);

/* The number of samples that have been heard since audio_open. Any thread. */
unsigned audio_played(void);

/* 0 is silent, 256 is as loud as the samples are. Any thread. A film that begins silently does not
 * take the car's sound away from the radio. */
void audio_set_volume(int volume);

/* The unit may give the car's sound to somebody else, such as the radio or a phone, and may return
 * it when a call is over. */
typedef enum AudioNews { AUDIO_NO_NEWS, AUDIO_WAS_TAKEN, AUDIO_WAS_RETURNED } AudioNews;

/* What has happened since the last call. After AUDIO_WAS_TAKEN the caller has to pause and then to
 * call audio_accept_loss; there is no sound until then. */
AudioNews audio_news(void);
void audio_accept_loss(void);

/* The film is closed. If no other follows soon, the car gets its sound back. */
void audio_close(void);

/* The program ends: gives the loudspeaker back and waits until that is done. */
void audio_shutdown(void);

/* For the log: how often the device had nothing to play, [0] because the player had delivered
 * nothing, [1] because our sound thread came too late. */
extern volatile int audio_underruns[2];
