# Code style

The formatters decide about spaces and line breaks: `make format` runs clang-format, prettier and ruff.
This page is about what they cannot decide.

## The reader comes first

Write for a contributor who opens the file for the first time and has never seen a head unit.

- **One idea per line and per function.** A function that needs section comments wants to be several functions. Aim for functions that fit on a screen and files under about 500 lines.
- **Names say what a thing is for.** `pending_requests`, not `asks`. Short names are fine for loop indexes, coordinates and the two or three locals of a tiny function.
- **Declare one variable per line**, unless they are a natural group such as `int x, y;`.
- **Early returns** instead of deep nesting. No nested conditional operators.
- **No clever tricks without a reason.** Where speed or the hardware forces one, a comment says so and what was measured.

## Comments

- Every file starts with a short comment: what it is responsible for, and what it is not.
- Every function in a header has a comment: what it does, who owns the memory, which thread may call it.
- Comments explain **why**. The code already says what.
- Facts that were learnt on a real car, or that contradict the documentation of a library, are worth gold. Write them down where the code depends on them, and say how you know.
- Plain English, full sentences, British or American spelling as long as a file agrees with itself. No jokes that need explaining.

## Vocabulary

Use one word for one thing:

| Word | Meaning |
|---|---|
| head unit, unit | the computer in the car's dashboard (Volvo calls it IHU) |
| host | the program around the engine: Windows CE on the unit, `src/desktop` on a PC |
| engine | the page engine in `src/engine` |
| runtime | the JavaScript in `src/runtime` that gives pages their DOM and web APIs |
| player | the media player in `src/media` |
| tile | an app's place on the unit's home screen; it can be *open* or *full screen* |
| site app | a web site with a tile of its own |
| toolbar, keyboard, video controls | what the browser draws around a page (`src/engine/ui`) |

## C and C++

- C11 in `src/host` and `src/platform`, C++17 in `src/engine`, `src/media` and `src/desktop`. No exceptions and no RTTI in the host.
- Types are `PascalCase`, functions and variables `snake_case`, constants and enumerators `UPPER_CASE`.
- In C, functions of a module share a prefix: `cookies_store`, `net_connect`. Everything else is `static`.
- Private members of a class end with an underscore: `scroll_top_`.
- Includes are written from `src/`: `#include "engine/view.h"`. Own header first, then the system's, then the libraries', then ours.
- `#pragma once` in headers.
- Memory has one owner. In C++ use `std::unique_ptr` with a deleter or a small RAII type rather than a pair of calls.
- The engine must not depend on the host and the host not on the engine: both know only `src/abi`.

## JavaScript

- ES modules, `const` by default, no classes where a function will do.
- The runtime is started anew for every page on a slow processor. Do no work at import time that can wait, and keep dependencies out.
- Web APIs follow the standard. When we support only a part, the comment names the part and the reason.

## Python and shell

- Python 3.10 or newer, type hints on public functions, `argparse` for tools, `pathlib` for paths.
- Shell scripts are POSIX `sh` with `set -eu`, unless they need more.

## Tests

- A bug fix comes with a test that fails without it.
- Test names are sentences about behaviour: `a cookie from another site is not sent`.
