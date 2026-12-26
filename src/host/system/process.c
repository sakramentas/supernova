/* SPDX-License-Identifier: MIT
 *
 * The program's threads and its emergency exit; host.h describes the functions.
 * Based on host.cpp of AYastrebov's sensus-apps (MIT).
 */
#include "host/host.h"

#include "host/system/library.h"
#include "host/system/run_log.h"

/* On Windows CE these are constants, not functions of the system. */
#define CURRENT_THREAD ((HANDLE)65)
#define CURRENT_PROCESS ((HANDLE)66)

/* The stack size given to CreateThread is what the stack may grow to, not what it begins with. */
#define STACK_SIZE_PARAM_IS_A_RESERVATION 0x10000

enum { DEFAULT_STACK = 256 << 10, EXIT_CODE_ABORT = 3 };

static BOOL set_priority(HANDLE thread, int priority) {
  static BOOL (*set_thread_priority)(HANDLE, int);
  if (!set_thread_priority) {
    const LibraryFunction functions[] = {{&set_thread_priority, L"SetThreadPriority"}};
    LIBRARY_LOAD(L"host", L"coredll.dll", functions);
  }
  return set_thread_priority && set_thread_priority(thread, priority);
}

void host_set_thread_priority(int priority) {
  set_priority(CURRENT_THREAD, priority);
}

int host_thread_start(DWORD (*work)(void *), void *arg) {
  return host_thread_start_with_stack(work, arg, DEFAULT_STACK);
}

int host_thread_start_with_stack(DWORD (*work)(void *), void *arg, unsigned stack) {
  return host_thread_start_with_priority(work, arg, stack, HOST_PRIORITY_BELOW_NORMAL);
}

int host_thread_start_with_priority(DWORD (*work)(void *), void *arg, unsigned stack,
                                    int priority) {
  HANDLE thread = CreateThread(0, stack, work, arg, STACK_SIZE_PARAM_IS_A_RESERVATION, 0);
  if (!thread) {
    ihu_log(L"[host] no thread: error %u", GetLastError());
    return 0;
  }
  set_priority(thread, priority);
  CloseHandle(thread);
  return 1;
}

void host_abort(void) {
  run_log_copy_to_usb();
  TerminateProcess(CURRENT_PROCESS, EXIT_CODE_ABORT);
  for (;;) {
    Sleep(1000);
  }
}
