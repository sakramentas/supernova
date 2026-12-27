# A Linux program inside a Windows CE program

The head unit runs Windows Embedded Compact 7. The engine and the media player are compiled as
ordinary static _Linux_ programs for ARM, and they run inside the Windows CE process of the app. This
page explains why that works, how the pieces are put together, and where the limits are.

You need it when you change `src/platform`, `tools/build/join.py` or the compiler flags, when you add
a library to the engine, or when a program works on a PC and falls over on the unit.

## Why

The compiler that belongs to Windows CE 7 is from 2008 and does not understand the libraries that make
up the engine (QuickJS-ng, litehtml, plutovg, FFmpeg). Current compilers come with a C and a C++
library for ARM Linux, but not for Windows CE.

A compiled ARM program consists of instructions for the processor, and those are the same under any
system. A _static_ Linux program carries its C library inside, so it touches the system in very few
places:

| Place                      | On Linux                                                   | Here                                                              |
| -------------------------- | ---------------------------------------------------------- | ----------------------------------------------------------------- |
| System calls               | the instruction `svc 0` enters the kernel                  | a call of the C function `__ce_syscall()`                         |
| Data of the present thread | a register of the processor that the kernel sets           | the variable `__ce_tp`                                            |
| The start                  | the kernel loads the file and prepares the first stack     | sections of the `.exe`, and the function `engine_entry()`         |
| Growing stack              | the kernel adds pages wherever the program touches them    | the host's thread touches the whole stack once before it begins   |

With these four taken care of, the rest of the program runs unchanged.

## The pieces

```
              one Windows CE process, one web.exe
 ┌──────────────────────────────────────────────────────────────┐
 │ host        src/host          Windows CE program (clang, PE) │  0x10000
 │             window, touch, network, files, sound, installer  │
 │                 │ EngineHost, EngineApi       │ MediaHost, MediaApi
 ├─────────────────▼────────────────────────┐    │              │
 │ engine      src/engine + QuickJS-ng,     │    │              │  first free address
 │             litehtml, plutovg            │    │              │  behind the host
 │   musl, libc++   (Linux program, ELF)    │    │              │
 │       │ __ce_syscall()                   │    │              │
 │   src/platform/syscalls.c ──► EngineHost │    │              │
 ├──────────────────────────────────────────┘    ▼              │
 │ media       src/media + FFmpeg                               │  first free address
 │   musl, libc++   (Linux program, ELF)                        │  behind the engine
 │       │ __ce_syscall()                                       │
 │   src/platform/syscalls.c ──► MediaHost                      │
 └──────────────────────────────────────────────────────────────┘
```

- **Host** (`src/host`): a normal Windows CE program. It is the only part that calls Windows CE.
- **Engine** and **media player**: two separate Linux programs. Each has its own copy of the C library,
  its own memory management and its own `syscalls.c`. They know nothing of each other.
- **The border** (`src/abi`): two tables of functions in each direction. Only integers and pointers
  cross it, see [Floating point](#floating-point-and-neon).

## Building

`make device` does this (`mk/toolchain.mk`, `mk/engine.mk`, `mk/media.mk`, `mk/host.mk`):

1. The host is compiled by clang for Windows on ARM and linked for the address `0x10000`
   (`build/device/host.exe`).
2. `join.py host.exe` prints the first free address behind the host. The engine is compiled by
   `zig cc -target arm-linux-musleabi` and linked with `--image-base` for exactly this address
   (`engine.elf`).
3. `join.py host.exe engine.elf` prints the first free address behind both, and the media player is
   linked for that one (`media.elf`).
4. `join.py host.exe engine.elf media.elf web.exe` puts the three together.

Zig is used as a compiler driver only: it brings clang, the C library musl and libc++ for ARM Linux,
and compiles the libraries with the same flags as our code.

### Joining (`tools/build/join.py`)

An ELF file for Linux and a PE file for Windows both say "put these bytes at this address, with these
rights". So every loadable segment of an ELF program becomes one more section of the `.exe`: `.web0`,
`.web1`... for the engine, `.meb0`, `.meb1`... for the player. The loader of Windows CE loads them like
all other sections and needs to know nothing about ELF. For example:

```
.text  .data  .reloc        the host
.web0  constants            .web1  code        .web2 .web3  data
.meb0  constants            .meb1  code        .meb2 .meb3  data
```

Because each program is linked for the place where it ends up, nothing has to be moved at the start.
This has consequences:

- The addresses depend on the size of the parts before. When the host grows, the engine has to be
  linked again. The makefile keeps a stamp file with the address in its name for that.
- `join.py` stops if a program is linked for another address than its place, if there is a hole
  between two segments, or if the header of the `.exe` has no room for another section.

The host does not know in advance where the programs begin. It has a small table
(`src/host/app/embedded.c`) that begins with the mark `0x45474E45 0x54415F45`. `join.py` finds the mark in the
`.exe` and writes over it: the entry address of the engine, a 1 and the address behind the engine, then
the same for the player. If the 1 is missing, the program was not joined, and the host says so in its log.

## Starting

```mermaid
sequenceDiagram
    participant H as host (engine thread)
    participant S as syscalls.c
    participant M as musl
    participant E as engine
    H->>H: touch the whole stack
    H->>S: engine_entry(EngineHost)
    S->>M: __libc_start_main()
    M->>S: __ce_syscall(set_tls), mmap...
    M->>E: constructors of C++
    M->>S: main()
    S->>S: longjmp out of it
    S->>E: engine_init(EngineHost)
    E-->>H: EngineApi
    loop as long as the app runs
        H->>E: touch, tick, draw...
        E->>H: fetch, read_file, log...
    end
```

The entry address of the ELF file is not the usual `_start` but `engine_entry()` in `syscalls.c`
(linker flag `-e engine_entry`). Linux passes a program its arguments, its environment and the
_auxiliary vector_ on the stack. `engine_entry()` builds the same list by hand, with the few entries
that musl reads:

| Entry                           | Why musl needs it                                                                  |
| ------------------------------- | ---------------------------------------------------------------------------------- |
| `AT_PHDR`, `AT_PHENT`, `AT_PHNUM` | the program headers; one of them describes the `thread_local` variables          |
| `AT_PAGESZ`                     | the size of a page, 4096                                                           |
| `AT_RANDOM`                     | random bytes for the stack protector and for `malloc`                              |
| `AT_HWCAP`                      | what the processor can do                                                          |

Then it calls musl's `__libc_start_main()`, which prepares the C library, runs the constructors of C++
and calls `main()`. Our `main()` leaves at once with `longjmp()`: if it returned, musl would call
`exit()`, and that would end the whole app. From then on the program is a library that is ready for
use.

The media player starts the same way, on its own thread, when a page opens the first video.

## Starting anew

When a program has failed, its data may be in any state, so it cannot go on. But the thread can end,
and the host can call `engine_entry()` a second time on a new one. A Linux program would be loaded
again from its file; here the same memory has to serve twice. So `syscalls.c` does the loader's work:

- The first call keeps a copy of everything that the program may write to, before anything has been
  written: the writable segments of the ELF file, about as large as their part in the file.
- `abort()`, an uncaught C++ exception and the end of the memory all lead to `EngineHost.abort`. The
  host ends the thread there and never comes back.
- The second call gives all chunks of memory back, writes the copy over the segments, sets the rest
  of them to zero and then does the same as the first one.

What the host has given to the program by itself, such as the bytes of a font file, the host has to
take back by itself (`src/host/app/engine_thread.c`). Why the app does all this instead of simply
ending: [When the engine fails](head-unit.md#when-the-engine-fails).

## System calls

In musl every system call goes through a handful of small functions with the instruction `svc 0`.
`third_party/patches/musl-ce.patch` changes them:

- `syscall_arch.h`: `__syscall0()` to `__syscall6()` call `__ce_syscall()`. The shortcut for reading the
  clock without a system call (the vDSO) is removed as well.
- `syscall_cp.s`: the same for calls at which a thread can be cancelled.
- `clone.s` and `vfork.s`: return the error `ENOSYS`. There are no new threads and no new processes.
- `restore.s` and `__unmapself.s`: places that are only reached with signals or with a thread that
  ends. They loop, because nothing sensible could follow.
- `pthread_arch.h` and `__aeabi_read_tp.s`: the thread pointer, see below.

`tools/build/fetch-deps.sh` applies the patch to the copy of musl that comes with zig. Zig compiles
musl from its source when a program is linked, so no other step is needed.

What the calls do is written down as a table in `src/platform/syscalls.c`. In short:

- **Memory**: `mmap` hands out pages of chunks of 1 MB or more that come from the host
  (`src/platform/pages.c`), 256 MB at most. `brk` and `mremap` fail on purpose; musl then takes other
  ways. When there is no memory left, only whoever asks for 4 MB or more in one piece gets a no. Whoever
  gets not even a small piece could not go on, so then the program [starts anew](#starting-anew).
- **Output**: everything that is printed goes to the host's log, so `printf()` and the messages of
  libraries can be seen there.
- **Time, random numbers, the end of the program**: functions of the host.
- **Files**: there are none. `open()` answers "no such file". The engine asks the host for files by
  name (`EngineHost.read_file`), and fonts and images are read from memory.
- **Everything else** answers `ENOSYS`, and the host's log gets the line `[sys] no call NNNN` once for
  each number. The numbers are those of Linux on ARM.

## Threads and thread-local storage

Compiled code and musl find the data of the present thread (`errno`, `thread_local` variables) through
the _thread pointer_. On Linux it is in a register of the processor (`p15, c13, c0, 3`), but that
register belongs to Windows CE. So:

- The compiler flag `-mtp=soft` makes compiled code call the function `__aeabi_read_tp()` instead of
  reading the register.
- The patch makes this function and musl's own `__get_tp()` return the variable `__ce_tp`.
- musl sets the thread pointer with a system call during the start, and `syscalls.c` stores it there.

There is one variable in each program, therefore **each program can have only one thread**. In each the
C library also believes that it is alone: its locks do nothing (`futex` always answers "done"). The
engine runs on one thread of the host, the player on another. That is no conflict, because they are two
programs with two copies of everything.

There is one exception: the thread that draws the screen calls `MediaApi.frame()` while the player
works on its own thread. This function must therefore not use `malloc`, `errno`, `thread_local`
variables or anything that may use them. It only exchanges pictures through atomic variables
(`src/media`).

### The stack

A stack in Windows CE grows page by page, and only in order. Compilers for Windows know this: before a
function with large local variables they insert a call to `__chkstk`, which touches every page on the
way down. Compilers for Linux do not, and the program may jump over a page that is not there yet.

So the host creates the threads with a fixed size (engine 1 MB, player 512 KB), and before the first
call into the program they touch nearly all of it (`stack_grow()` in `src/host/util/stack.c`). QuickJS
is told to stop scripts that need more than 600 KB of stack (`src/engine/script/script_context.cpp`).

## Floating point and NEON

**The border.** The host is compiled for Windows on ARM, where floating point arguments travel in the
registers of the floating point unit. The Linux programs are built with `-mfloat-abi=softfp`: they calculate in these registers too, but pass
arguments in the ordinary ones. A `float` as an argument between the host and a program would arrive as
garbage. That is why only integers and pointers may appear in `src/abi`.

**Which registers.** The programs of the unit itself use no vector instructions (NEON) and only 16 of
the 32 double registers. Our code is compiled for the same set
(`-mcpu=cortex_a9-neon-d32+strict_align`), so it does not depend on whether Windows CE saves the others
when it switches between threads.

**The media player** is much faster with NEON. FFmpeg contains NEON code and chooses at run time. The
host tries it out before the first video (`src/host/video/neon_check.c`, with the two functions of
`src/host/crt/neon_registers.s`): four threads fill the upper 16 double registers with different numbers, give way to
each other and look whether the numbers are still there. The result is passed to `MediaApi.start()`.
Before the test a note is written to the app's data folder. If the app falls over with NEON, the note
is still there at the next start, and the player stays with the slow way.

**Alignment.** `strict_align` in the engine and `-mno-unaligned-access` in the host keep the compiler
from reading numbers from addresses that are not a multiple of their size.

## The other way round: a runtime for the host

The host has the opposite problem: clang compiles it for Windows, but there is no Microsoft runtime
library to link against. The folder `src/host/crt` fills the gap:

- `compiler_helpers.c`: the helper functions that a compiler for Windows on ARM calls: 32-bit and 64-bit
  division (the code is compiled for the Cortex-A9, which has no division instruction), conversions
  between 64-bit integers and floating point, and `__chkstk`. Their names and register conventions are
  fixed by the compiler.
- `memory.c`: `memcpy()` and its relatives, which clang also calls on its own account.
- `start.c`: the C start-up, `WinMainCRTStartup()`, which stores the instance and the command
  line and calls `ihu_main()`.

They have nothing to do with the Linux programs, which bring their own.

## What does not work

- Threads, processes and signals. A library that wants a thread has to be built without
  (`--disable-pthreads` for FFmpeg, `LITEHTML_NO_THREADS` for litehtml).
- Files, directories, sockets, standard input. There are functions of the host for what is needed.
- Mapping files into memory.
- Shared libraries: both programs are static and linked for one fixed address.
- Memory protection: `mprotect` answers "done" and does nothing.
- More than one engine or player in a process.

## Adding a library

1. Build it with the flags of `mk/toolchain.mk` for `TARGET=device`. The flags `-mtp=soft` and
   `-mfloat-abi=softfp` are not optional.
2. Switch off its threads and its file access.
3. Run the package in the simulator and look for `[sys] no call NNNN` in the log. Such a call is not
   always an error; many programs ask for something and go on without it.
4. Look at the size: `join.py` prints how much memory the joined program needs.

## Looking for faults

- `tools/simulator/bare_engine.py` runs `engine.elf` by itself on an emulated processor, without Windows CE. It
  always takes the same course, counts instructions and says where a fault happened.
- `llvm-objdump -d build/device/engine.elf` and `llvm-nm` work with the addresses of the running
  program, because it is never moved. An address from a log of the unit can be looked up directly.
- `make desktop` builds the same engine as a normal PC program. What fails there too has nothing to do
  with this page.
