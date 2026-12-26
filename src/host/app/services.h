/* SPDX-License-Identifier: MIT
 *
 * What the page engine and the media player both need from the outside: memory, a clock, random
 * numbers and the log. They are the first members of EngineHost and MediaHost (src/abi) and have
 * the meaning that is described there. Any thread may call them.
 */
#pragma once

void *service_alloc(unsigned bytes);
void service_release(void *memory);
void service_log(const char *text);
unsigned service_ticks(void);
void service_utc(long long *ms_since_1970);
void service_random(void *to, unsigned bytes);
