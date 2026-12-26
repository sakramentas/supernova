/* SPDX-License-Identifier: MIT */
#include "host/app/embedded.h"

typedef struct EmbeddedProgram {
  unsigned entry;
  unsigned is_joined; /* exactly 1 when `entry` is valid */
} EmbeddedProgram;

/* tools/build/join.py looks for the first eight bytes, "ENGE_AT", in the finished program and
 * writes the true values over them. Therefore this has to lie in the section for data with initial
 * values, and the compiler must not think that it knows them. */
__attribute__((used, section(".data"))) static volatile struct {
  EmbeddedProgram engine;
  EmbeddedProgram player;
} programs = {.engine = {0x45474E45, 0x54415F45}};

static void *entry_of(const volatile EmbeddedProgram *program) {
  return program->is_joined == 1 ? (void *)program->entry : 0;
}

void *embedded_engine_entry(void) {
  return entry_of(&programs.engine);
}

void *embedded_player_entry(void) {
  return entry_of(&programs.player);
}
