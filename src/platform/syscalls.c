/* SPDX-License-Identifier: MIT
 *
 * The operating system for a Linux program that has none.
 *
 * The page engine and the media player are static Linux ARM programs, but on the head unit they run
 * inside a Windows CE process (docs/architecture/linux-on-ce.md tells the whole story). A static
 * Linux program depends on its system in three places only, and this file stands in for all of
 * them:
 *
 *   1. System calls. third_party/patches/musl-ce.patch replaces the instruction "svc 0" in the C
 *      library (musl) with a call to __ce_syscall(), which does the work with the few functions of
 *      the host. No Linux kernel is ever asked.
 *   2. The thread pointer. Linux keeps it in a register of the processor that belongs to Windows CE
 *      here, so the patched musl reads the variable __ce_tp instead.
 *   3. The start. engine_entry() does what the kernel and the C library's crt1.o do for a program
 *      before main(). It is the entry address of the ELF file and the only address that the host
 *      needs to know. When the program has failed, a second call starts it anew.
 *
 * Each of the two programs has a copy of this file and of the C library, with its own memory and
 * its own thread pointer. There is room for one thread in each: whatever could make a second one
 * fails.
 */
#include "abi/engine_api.h"
#include "platform/pages.h"

#include <elf.h>
#include <errno.h>
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <time.h>

/* For the media player this is really a MediaHost, whose first members are the same. Only those are
 * used here. volatile: clear_data() overwrites it, and the compiler does not see that. */
static const EngineHost *volatile host;

/* The address of the thread's data (errno, thread_local variables), for the patched musl. */
unsigned long __ce_tp;

/* ---- output: whatever is printed goes to the host's log, line by line ---- */

static void print(const char *text, size_t size) {
  static char line[512];
  static size_t length;
  for (; size--; text++) {
    if (*text != '\n') {
      line[length++] = *text;
    }
    if (*text == '\n' || length == sizeof line - 1) {
      line[length] = 0;
      host->log(line);
      length = 0;
    }
  }
}

static long print_all(const struct iovec *parts, long count) {
  long written = 0;
  for (long i = 0; i < count; i++) {
    print(parts[i].iov_base, parts[i].iov_len);
    written += parts[i].iov_len;
  }
  return written;
}

/* ---- clocks ---- */

/* The host's clock has 32 bits and starts again after 49 days. This one goes on. */
static long long monotonic_ms(void) {
  static unsigned last;
  static long long earlier_rounds;
  const unsigned now = host->ticks();
  if (now < last) {
    earlier_rounds += 1ll << 32;
  }
  last = now;
  return earlier_rounds + now;
}

/* All clocks but CLOCK_REALTIME are the same here. */
static long long clock_ms(long clock) {
  if (clock != CLOCK_REALTIME) {
    return monotonic_ms();
  }
  long long ms;
  host->utc(&ms);
  return ms;
}

/* ---- the end ---- */

/* When a program without a way out asks for memory in pieces of this size, it can do without: it is
 * a picture, or the text of a page. Whoever gets no smaller piece cannot go on. */
enum { OPTIONAL_PIECE = 4 << 20 };

static int memory_was_refused;

static _Noreturn void end_program(void) {
  host->abort(memory_was_refused ? ABORT_NO_MEMORY : ABORT_ERROR);
  for (;;) { /* the host does not come back */
  }
}

static long map_memory(size_t bytes) {
  void *pages = pages_allocate(bytes);
  if (pages) {
    return (long)pages;
  }
  char line[100];
  snprintf(line, sizeof line, "[sys] no memory for %u KB more: %u MB are taken",
           (unsigned)(bytes >> 10), pages_taken_mb());
  host->log(line);
  memory_was_refused = 1;
  if (bytes < OPTIONAL_PIECE) {
    end_program();
  }
  return -ENOMEM;
}

/* ---- the system calls
 * ----------------------------------------------------------------------------
 *
 *   What musl calls                       What happens here
 *   ------------------------------------ ----------------------------------------------------------
 *   mmap2, munmap                         pages_allocate(), pages_free(); files cannot be mapped
 *   mprotect, madvise                     nothing; all memory can be read and written
 *   brk                                   fails: malloc then uses mmap for everything
 *   mremap                                fails: realloc then copies
 *   write, writev                         to the host's log, whatever the file
 *   clock_gettime (32 and 64 bits)        the host's clocks
 *   getrandom                             the host's random numbers
 *   exit, exit_group, kill, tkill         the host ends the thread (abort() ends here too)
 *   set_tls                               stores the thread pointer
 *   set_tid_address, gettid, getpid       1
 *   futex, rt_sigprocmask, rt_sigaction,  nothing, but reported as done: with one thread nobody
 *   set_robust_list                       has to wait, and there are no signals
 *   ioctl                                 "not a terminal"
 *   open, openat, readlink                "no such file": the engine asks the host for files by
 * name everything else                       "no such call", with one line in the log
 *
 * As in Linux a result from -4095 to -1 is an error number. */

/* ARM has a private call for the thread pointer, which <sys/syscall.h> does not name. */
enum { SYS_ARM_SET_TLS = 0xf0005 };

/* Helps to find out what a library wants when a new version of it does not work. */
static void log_unknown_call(long number) {
  static unsigned char was_logged[512];
  if (number < 0 || number >= (long)sizeof was_logged || was_logged[number]) {
    return;
  }
  was_logged[number] = 1;

  /* Without printf, which would need system calls itself. */
  char line[] = "[sys] no call 0000";
  char *digit = line + sizeof line - 1;
  for (int i = 0; i < 4; i++) {
    *--digit = (char)('0' + number % 10);
    number /= 10;
  }
  host->log(line);
}

/* The patched musl calls this for every system call. The arguments are those of Linux on ARM. */
long __ce_syscall(long number, long a, long b, long c, long d, long e, long f) {
  (void)d;
  (void)f;
  switch (number) {
  /* memory */
  case SYS_mmap2: /* address, size, protection, flags, file, offset */
    return e == -1 ? map_memory((size_t)b) : -ENODEV;
  case SYS_munmap:
    pages_free((char *)a, (size_t)b);
    return 0;
  case SYS_mprotect:
  case SYS_madvise:
    return 0;
  case SYS_brk:
    return 0;
  case SYS_mremap:
    return -ENOMEM;

  /* output */
  case SYS_write:
    print((const char *)b, (size_t)c);
    return c;
  case SYS_writev:
    return print_all((const struct iovec *)b, c);

  /* time and random numbers */
  case SYS_clock_gettime64: {
    const long long ms = clock_ms(a);
    long long *seconds_and_nanoseconds = (long long *)b;
    seconds_and_nanoseconds[0] = ms / 1000;
    seconds_and_nanoseconds[1] = ms % 1000 * 1000000;
    return 0;
  }
  case SYS_clock_gettime32: {
    const long long ms = clock_ms(a);
    long *seconds_and_nanoseconds = (long *)b;
    seconds_and_nanoseconds[0] = (long)(ms / 1000);
    seconds_and_nanoseconds[1] = (long)(ms % 1000 * 1000000);
    return 0;
  }
  case SYS_getrandom:
    host->random((void *)a, (unsigned)b);
    return b;

  /* the end */
  case SYS_exit:
  case SYS_exit_group:
  case SYS_tkill:
  case SYS_kill:
    end_program();

  /* the only thread */
  case SYS_ARM_SET_TLS:
    __ce_tp = (unsigned long)a;
    return 0;
  case SYS_set_tid_address:
  case SYS_gettid:
  case SYS_getpid:
    return 1;
  case SYS_futex:
  case SYS_rt_sigprocmask:
  case SYS_rt_sigaction:
  case SYS_set_robust_list:
    return 0;

  /* files */
  case SYS_ioctl:
    return -ENOTTY;
  case SYS_openat:
  case SYS_open:
  case SYS_readlink:
    return -ENOENT;
  }
  log_unknown_call(number);
  return -ENOSYS;
}

/* ---- the start
 * -----------------------------------------------------------------------------------
 *
 * Linux starts a program with a stack that holds its arguments, its environment and the "auxiliary
 * vector", a list of facts about the program and the system. crt1.o passes that on to musl's
 * __libc_start_main(), which sets up the C library, runs the constructors of C++ and calls main().
 * engine_entry() builds such a list and calls the same function. When main() is reached, everything
 * is ready, and longjmp() leaves the call: a return would end in exit(), and that would end the
 * whole app. */

extern int __libc_start_main(int (*main)(int, char **, char **), int argument_count,
                             char **arguments, void (*init)(void), void (*fini)(void),
                             void (*loader_fini)(void));

/* The linker puts this symbol at the beginning of the program. */
extern const Elf32_Ehdr __ehdr_start;

static jmp_buf library_is_ready;

static int main_reached(int argument_count, char **arguments, char **environment) {
  (void)argument_count;
  (void)arguments;
  (void)environment;
  longjmp(library_is_ready, 1);
}

static void do_nothing(void) {}

/* What the processor can do, as bits of AT_HWCAP. The names are those of Linux. */
enum { HWCAP_VFP = 1 << 6, HWCAP_VFPV3 = 1 << 13, HWCAP_TLS = 1 << 15 };

static void start_c_library(void) {
  static uint32_t random_seed[4];
  host->random(random_seed, sizeof random_seed);

  /* musl keeps pointers to all this, so it has to stay. */
  static struct {
    const char *arguments[2];
    const char *environment[1];
    uintptr_t auxiliary[7][2];
  } stack;

  stack.arguments[0] = "engine";
  const uintptr_t facts[][2] = {
      /* where the program headers are: one of them describes the thread_local variables */
      {AT_PHDR, (uintptr_t)&__ehdr_start + __ehdr_start.e_phoff},
      {AT_PHENT, sizeof(Elf32_Phdr)},
      {AT_PHNUM, __ehdr_start.e_phnum},
      {AT_PAGESZ, PAGE_SIZE},
      {AT_RANDOM, (uintptr_t)random_seed},
      {AT_HWCAP, HWCAP_TLS | HWCAP_VFP | HWCAP_VFPV3},
      {AT_NULL, 0},
  };
  _Static_assert(sizeof facts == sizeof stack.auxiliary, "one row for each fact");
  memcpy(stack.auxiliary, facts, sizeof facts);

  if (!setjmp(library_is_ready)) {
    __libc_start_main(main_reached, 1, (char **)stack.arguments, do_nothing, do_nothing,
                      do_nothing);
  }
}

/* ---- starting anew
 * --------------------------------------------------------------------------------
 *
 * A program that has failed cannot go on: its data may be in any state. But the host can end the
 * thread and call engine_entry() again on another one. For that everything that the program may
 * write to must be as the linker left it. So the first call keeps a copy. */

/* Behind the volatile lies the same reason as with `host`. */
static char *volatile fresh_data;
static volatile int was_started;

typedef enum DataWork { KEEP_DATA, BRING_BACK_DATA } DataWork;

/* Copies everything that the program may write to into `copy`, or back from there. Behind it lies
 * the memory that the linker wants to be zero. `copy` may be 0 to learn only how much it is.
 *
 * On the way back this overwrites all variables in this file, so it uses none. */
static __attribute__((noinline)) size_t work_on_data(DataWork work, char *copy) {
  const Elf32_Phdr *segment = (const Elf32_Phdr *)((uintptr_t)&__ehdr_start + __ehdr_start.e_phoff);
  size_t copied = 0;
  for (int i = 0; i < __ehdr_start.e_phnum; i++, segment++) {
    if (segment->p_type != PT_LOAD || !(segment->p_flags & PF_W)) {
      continue;
    }
    char *data = (char *)segment->p_vaddr;
    if (copy && work == KEEP_DATA) {
      memcpy(copy + copied, data, segment->p_filesz);
    } else if (copy) {
      memcpy(data, copy + copied, segment->p_filesz);
      memset(data + segment->p_filesz, 0, segment->p_memsz - segment->p_filesz);
    }
    copied += segment->p_filesz;
  }
  return copied;
}

/* Returns 0 if there is no copy. */
static int bring_back_data(void) {
  char *copy = fresh_data;
  if (!copy) {
    return 0;
  }
  pages_free_all();
  work_on_data(BRING_BACK_DATA, copy);
  fresh_data = copy;
  return 1;
}

/* The host calls this first, through the entry address of the ELF file, and again after a call of
 * abort(), when the thread that failed has ended. It returns 0 if that is not possible.
 *
 * In the media player the arguments and the result are really a MediaHost and a MediaApi; its
 * engine_init() knows. */
const EngineApi *engine_entry(const EngineHost *engine_host) {
  if (was_started && !bring_back_data()) {
    return 0;
  }
  if (!was_started && (fresh_data = engine_host->alloc((unsigned)work_on_data(KEEP_DATA, 0)))) {
    work_on_data(KEEP_DATA, fresh_data);
  }
  was_started = 1;
  host = engine_host;
  pages_init((PageSource){.alloc = engine_host->alloc, .release = engine_host->release});
  start_c_library();
  return engine_init(engine_host);
}
