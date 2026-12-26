/* SPDX-License-Identifier: MIT
 *
 * Whether the car is being driven. Videos show no pictures then.
 *
 * From AYastrebov's sensus-apps (slint-showcase/host/car), reduced to the part that is needed
 * here. The way to ask was learnt from SensusAuto.
 *
 * We have not seen this work in a car yet. So the code that starts it keeps a note in the data
 * folder while it is tried for the first time, and does not try again if the program did not
 * survive that.
 */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* From now on the car tells when it begins and stops to drive. Returns 1 if the unit agreed.
 * GUI thread only. */
int car_watch_start(void);
void car_watch_stop(void);

/* The last message: -1 there has been none, 0 everything may be used, 1 restricted, because the
 * car moves. *level is a number that comes with it; it is only used in the log. */
int car_driving_state(int *level);

#ifdef __cplusplus
}
#endif
