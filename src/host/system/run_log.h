/* SPDX-License-Identifier: MIT
 *
 * The log of the program, a file in its data folder, and its copies on a USB stick. In a car
 * there is no other way to see a log.
 *
 *   data\view.log     this run        Supernova.log on the stick
 *   data\before.log   the run before  Supernova-before.log
 *   data\held.log     only there after the crash guard has held the app back; Supernova-held.log
 *   data\trouble.log  when the program was stuck, and in what; Supernova-trouble.log. It stays, so
 *                     that somebody can fetch it days later
 *
 * The app of a site has its number in the names on the stick, such as Supernova-F0.log.
 *
 * ihu_log writes the lines, see log.c.
 */
#pragma once

#include <ihu/ihu.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Keeps the log of the last run as before.log and begins a new one. */
void run_log_start(void);

/* Begins held.log instead and leaves the logs of the runs that failed alone. */
void run_log_start_held(void);

/* held.log is no longer of interest. */
void run_log_remove_held(void);

/* Adds a line to trouble.log: when it was, and the two texts one after the other. For things that
 * must be found out about even if the program ends right after. Waits for the drive. Any thread. */
void run_log_note_trouble(const wchar_t *what, const wchar_t *detail);

/* Copies all logs to every USB stick. Any thread. */
void run_log_copy_to_usb(void);

/* The same, but only if there is another stick than the last time or the log has grown. To be
 * called every few seconds, because somebody may plug in the stick at any time. One thread. */
void run_log_poll_usb(void);

#ifdef __cplusplus
}
#endif
