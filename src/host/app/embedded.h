/* SPDX-License-Identifier: MIT
 *
 * The two programs that lie behind this one in the same .exe: the page engine and the media
 * player. Both are static Linux programs (docs/architecture/linux-on-ce.md).
 */
#pragma once

/* The addresses of engine_init (abi/engine_api.h) and of its counterpart in the player, which takes
 * a MediaHost and returns a MediaApi. 0: tools/build/join.py has not joined the programs. */
void *embedded_engine_entry(void);
void *embedded_player_entry(void);

/* The first address behind both, which is also the end of the whole .exe in memory; or 0. */
unsigned embedded_programs_end(void);
