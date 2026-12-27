/* SPDX-License-Identifier: MIT
 *
 * See fault_guard.h. Windows CE asks "vectored exception handlers" before it ends a program. Ours
 * answers "go on", but at another place.
 *
 * Not yet in a car: the layout of the records is that of the public headers of Windows CE. Before
 * anything is changed, a comparison shows whether it is right.
 */
#include "host/system/fault_guard.h"

#include "host/app/embedded.h"
#include "host/system/library.h"

/* What a handler answers */
enum { GO_ON = -1, NOT_MINE = 0 };

/* The highest bits of a code that is an error, and not only a message between programs */
static const DWORD ERROR_BITS = 0xC0000000u;

/* Bits of the processor's state: it runs Thumb code, and it is inside an "if-then" block */
enum { STATE_THUMB = 1 << 5, STATE_IF_THEN = 0x0600FC00 };

/* EXCEPTION_RECORD */
typedef struct ExceptionRecord {
  DWORD code;
  DWORD flags;
  struct ExceptionRecord *next;
  DWORD address;
} ExceptionRecord;

/* CONTEXT for ARM, as far as it is needed */
typedef struct ProcessorContext {
  DWORD flags;
  DWORD r[13];
  DWORD sp;
  DWORD lr;
  DWORD pc;
  DWORD state;
} ProcessorContext;

/* EXCEPTION_POINTERS */
typedef struct ExceptionPointers {
  ExceptionRecord *record;
  ProcessorContext *context;
} ExceptionPointers;

/* The host's own code begins here. The linker makes this symbol. */
extern const char __ImageBase;

typedef struct ProtectedThread {
  int is_taken;       /* somebody has this place */
  volatile DWORD top; /* where its stack was when it asked for protection; 0: not yet */
  unsigned stack_size;
  FaultHandler caught;
} ProtectedThread;

enum { MAX_THREADS = 2 }; /* the engine's and the player's */

static ProtectedThread threads[MAX_THREADS];

static ProtectedThread *thread_with_stack(DWORD address) {
  for (int i = 0; i < MAX_THREADS; i++) {
    DWORD top = threads[i].top;
    if (top && address <= top && top - address < threads[i].stack_size) {
      return &threads[i];
    }
  }
  return 0;
}

/* Runs on the thread that has failed, below everything that lies on its stack. So the address of
 * any variable tells which thread it is. */
static LONG on_exception(const ExceptionPointers *exception) {
  const ExceptionRecord *record = exception->record;
  ProcessorContext *context = exception->context;
  ProtectedThread *thread = thread_with_stack((DWORD)&record);
  int is_error = (record->code & ERROR_BITS) == ERROR_BITS;
  int is_ours = record->address >= (DWORD)&__ImageBase && record->address < embedded_programs_end();
  int layout_is_right = (context->pc | 1) == (record->address | 1);
  if (!thread || !is_error || !is_ours || !layout_is_right) {
    return NOT_MINE;
  }
  DWORD target = (DWORD)thread->caught;
  context->r[0] = record->code;
  context->r[1] = record->address;
  context->sp = thread->top & ~7u;
  context->lr = 0;
  context->pc = target & ~1u;
  context->state = (context->state & ~(DWORD)STATE_IF_THEN) | (target & 1 ? STATE_THUMB : 0);
  return GO_ON;
}

static void install_handler(void) {
  static int is_installed;
  static HANDLE (*add_handler)(DWORD first, LONG (*handler)(const ExceptionPointers *));
  if (is_installed) {
    return;
  }
  is_installed = 1;
  static const LibraryFunction functions[] = {{&add_handler, L"AddVectoredExceptionHandler"}};
  if (LIBRARY_LOAD(L"guard", L"coredll.dll", functions) == LIBRARY_COMPLETE) {
    add_handler(1, on_exception);
  }
}

void fault_guard_protect(unsigned stack_size, FaultHandler caught) {
  DWORD here = (DWORD)__builtin_frame_address(0);
  install_handler();
  for (int i = 0; i < MAX_THREADS; i++) {
    if (!__atomic_exchange_n(&threads[i].is_taken, 1, __ATOMIC_ACQ_REL)) {
      threads[i].stack_size = stack_size;
      threads[i].caught = caught;
      __atomic_store_n(&threads[i].top, here, __ATOMIC_RELEASE);
      return;
    }
  }
}

void fault_guard_leave(void) {
  ProtectedThread *thread = thread_with_stack((DWORD)__builtin_frame_address(0));
  if (thread) {
    thread->top = 0;
    __atomic_store_n(&thread->is_taken, 0, __ATOMIC_RELEASE);
  }
}
