/* SPDX-License-Identifier: MIT
 *
 * Signals, made of the automatic events of Windows CE.
 */
#include "host/util/signal.h"
#include "host/util/coredll.h"

enum { POLL_MS = 15 };

static BOOL (*event_modify)(HANDLE event, DWORD what);
static DWORD (*wait_for_single_object)(HANDLE event, DWORD ms);

void signal_init(Signal *signal) {
  /* security, manual reset, set from the beginning, name */
  HANDLE (*create_event)(void *, BOOL, BOOL, const wchar_t *);
  *(void **)&create_event = coredll_function(L"CreateEventW");
  *(void **)&event_modify = coredll_function(L"EventModify");
  *(void **)&wait_for_single_object = coredll_function(L"WaitForSingleObject");
  if (create_event && event_modify && wait_for_single_object) {
    signal->event = create_event(0, 0, 0, 0);
  }
}

void signal_raise(Signal *signal) {
  if (signal->event) {
    event_modify(signal->event, EVENT_SET);
  }
}

void signal_wait(Signal *signal, DWORD ms) {
  if (signal->event) {
    wait_for_single_object(signal->event, ms);
  } else {
    Sleep(ms < POLL_MS ? ms : POLL_MS);
  }
}
