/* SPDX-License-Identifier: MIT
 *
 * A thread for everything that has to do with drives and is not urgent: it writes the log, copies
 * it to a USB stick, looks after the app's icon, and tells the crash guard that the program runs
 * well. A drive can take long, and the GUI thread must not wait for one.
 */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* Once, as soon as there is a log. looks_after_icon: 0 if the program has to stay out of the unit's
 * way. */
void housekeeper_start(int looks_after_icon);

#ifdef __cplusplus
}
#endif
