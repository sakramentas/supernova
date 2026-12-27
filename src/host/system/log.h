/* SPDX-License-Identifier: MIT
 *
 * What the housekeeper does with the lines that ihu_log collects; see log.c.
 */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* The housekeeper: writes the new lines to the file. */
void log_write(void);

/* Any other thread: returns when all lines are in the file, or after a short while. For the end of
 * the program. */
void log_wait_until_written(void);

#ifdef __cplusplus
}
#endif
