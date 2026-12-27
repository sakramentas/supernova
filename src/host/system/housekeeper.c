/* SPDX-License-Identifier: MIT */
#include "host/system/housekeeper.h"

#include "host/host.h"
#include "host/site_apps/launcher_icons.h"
#include "host/system/crash_guard.h"
#include "host/system/log.h"
#include "host/system/run_log.h"

enum { ROUND_MS = 250, USB_CHECK_ROUNDS = 40, FIRST_USB_CHECK = 4, ICON_CHECK = 20 };

static DWORD keep_house(void *looks_after_icon) {
  for (unsigned round = 0;; round++) {
    log_write();
    crash_guard_poll();
    if (round % USB_CHECK_ROUNDS == FIRST_USB_CHECK) {
      run_log_poll_usb();
    }
    if (round == ICON_CHECK && looks_after_icon) { /* the start is over, and nobody is waiting */
      launcher_icons_repair_own();
    }
    Sleep(ROUND_MS);
  }
}

void housekeeper_start(int looks_after_icon) {
  host_thread_start(keep_house, (void *)(size_t)looks_after_icon);
}
