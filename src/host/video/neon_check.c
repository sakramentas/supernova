/* SPDX-License-Identifier: MIT */
#include "host/video/neon_check.h"
#include "host/host.h"

/* neon.s: write and read the registers d16 to d31 */
void neon_fill(const void *words);
void neon_read(void *words);

enum {
  WORDS = 32, /* in the sixteen registers */
  HELPERS = 3,
  ROUNDS = 40,
  BUSY_STEPS = 20000,
  HELPER_PATIENCE = 500, /* times 10 ms */
};

static volatile int helpers_at_work;
static volatile int values_were_lost;

/* Every second round sleeps, so that another thread certainly runs in between. The others keep the
 * processor busy until the system itself switches. */
static void pause_between(int round) {
  if (round % 2) {
    Sleep(1);
    return;
  }
  for (volatile int i = 0; i < BUSY_STEPS; i++) {
  }
}

static void check_registers(unsigned thread_number) {
  unsigned written[WORDS];
  unsigned found[WORDS];
  for (int round = 0; round < ROUNDS; round++) {
    for (unsigned i = 0; i < WORDS; i++) {
      written[i] = thread_number * 0x01010101u + i * 77 + (unsigned)round;
    }
    neon_fill(written);
    pause_between(round);
    neon_read(found);
    if (memcmp(written, found, sizeof written)) {
      values_were_lost = 1;
    }
  }
}

static DWORD help(void *thread_number) {
  check_registers((unsigned)thread_number);
  __atomic_sub_fetch(&helpers_at_work, 1, __ATOMIC_ACQ_REL);
  return 0;
}

int neon_registers_are_kept(void) {
  helpers_at_work = HELPERS;
  for (unsigned i = 1; i <= HELPERS; i++) {
    if (!host_thread_start(help, (void *)i)) {
      __atomic_sub_fetch(&helpers_at_work, 1, __ATOMIC_ACQ_REL);
    }
  }
  check_registers(HELPERS + 1);
  for (int i = 0; i < HELPER_PATIENCE && __atomic_load_n(&helpers_at_work, __ATOMIC_ACQUIRE); i++) {
    Sleep(10);
  }
  ihu_log(L"[video] the NEON registers are %s", values_were_lost ? L"NOT kept" : L"kept");
  return !values_were_lost;
}
