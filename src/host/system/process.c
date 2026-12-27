/* SPDX-License-Identifier: MIT
 *
 * The program's threads and its emergency exit; host.h describes the functions.
 * Based on host.cpp of AYastrebov's sensus-apps (MIT).
 */
#include "host/host.h"

#include "host/system/library.h"
#include "host/util/coredll.h"

/* On Windows CE this is a constant, not a function of the system. */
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

int host_thread_start(DWORD (*work)(void *), void *arg) {
  return host_thread_start_with_stack(work, arg, DEFAULT_STACK);
}

int host_thread_start_with_stack(DWORD (*work)(void *), void *arg, unsigned stack) {
  return host_thread_start_with_priority(work, arg, stack, HOST_PRIORITY_LOWEST);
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

void host_thread_end(void) {
  void (*exit_thread)(DWORD) = 0;
  *(void **)&exit_thread = coredll_function(L"ExitThread");
  if (exit_thread) {
    exit_thread(0);
  }
  for (;;) {
    Sleep(INFINITE);
  }
}

void host_end_now(void) {
  TerminateProcess(CURRENT_PROCESS, EXIT_CODE_ABORT);
  for (;;) {
    Sleep(1000);
  }
}
