# SPDX-License-Identifier: MIT
"""Loads the simulator of the sensus-apps project, with a few changes.

The original (`sim/ihu-sim.py` and `sim/ihu-tile-sim.py` there) runs a head unit program instruction
by instruction and answers its calls to Windows CE and Qt. It was made for small apps. We change its
source while it is loaded rather than keep a copy:

- more memory, and a stack for threads as deep as the program asks for,
- no interruption of the second thread by a timer. Unicorn, the processor emulator, sometimes
  damages registers when it is stopped that way,
- the right place to go on after a system call. Unicorn sometimes says that the program counter is
  still before the call, and the lines before the call would run twice,
- optionally a slower clock, see SIM_SLOW in simulate.py,
- threads that end themselves, and faults of the program that it handles itself (threads.py).

If the original changes in one of these places, loading stops with a message.
"""

from __future__ import annotations

import importlib.util
import os
import sys
from collections.abc import Callable
from pathlib import Path
from types import ModuleType

ROOT = Path(__file__).resolve().parents[3]
SOURCE = Path(os.environ.get("SENSUS_APPS", ROOT / "deps/ayastrebov/sensus-apps/source")) / "sim"
MEMORY_MB = 224

# Parts of the names of C++ functions that may be called on any thread
ANY_THREAD = ("IPI_", "NString", "@QVICIFResourceStat@", "@QVICIFMedia@")


def _load(name: str, file_name: str, change: Callable[[str], str]) -> ModuleType:
    path = SOURCE / file_name
    module = importlib.util.module_from_spec(importlib.util.spec_from_loader(name, None))
    module.__file__ = str(path)
    module.ANY_THREAD = ANY_THREAD
    sys.modules[name] = module
    exec(compile(change(path.read_text()), str(path), "exec"), module.__dict__)
    return module


def _replace_once(source: str, old: str, new: str) -> str:
    if source.count(old) != 1:
        raise SystemExit(
            f"The simulator has changed, tools/simulator/unit/base.py must follow: {old!r}"
        )
    return source.replace(old, new)


def _change_core(source: str) -> str:
    slowness = float(os.environ.get("SIM_SLOW", "1"))
    uptime = "getattr(self.o, 'uptime', 0)"
    source = _replace_once(source, "MEM = 64 << 20", f"MEM = {MEMORY_MB} << 20")
    return _replace_once(
        source,
        f"return int((self.now() + {uptime}) * 1000)",
        f"return int((self.now() / {slowness} + {uptime}) * 1000)",
    )


def _change_tile(source: str) -> str:
    source = _replace_once(
        source,
        "spec = importlib.util.spec_from_file_location('ihu_sim', HERE / 'ihu-sim.py')\n"
        "S = importlib.util.module_from_spec(spec)\n"
        "spec.loader.exec_module(S)",
        'S = sys.modules["ihu_sim"]',
    )
    # names of C++ functions that installer.py and sound.py answer, on any thread
    source = _replace_once(
        source,
        "if name[:1] == '?' or",
        "if name[:1] == '?' and not any(part in name for part in ANY_THREAD) or",
    )
    source = _replace_once(source, "size = S.A, 0x40000", "size = S.A, max(stack, 0x40000)")
    # The hook of a system call is told the right address: keep it for the loop that goes on there.
    source = _replace_once(
        source,
        "lambda uc, *_: uc.emu_stop()",
        "lambda uc, at, *_: (stopped.append(at), uc.emu_stop())",
    )
    source = _replace_once(source, "S.cover(u)\n", "S.cover(u)\n        stopped = []\n")
    source = _replace_once(
        source,
        "except S.UcError as e: self.error = ",
        "except S.UcError as e: self.error = self.error if self.handled(u) else ",
    )
    source = _replace_once(
        source,
        "pc = u.reg_read(A.UC_ARM_REG_R12)",
        "pc = end if name == 'ExitThread' else u.reg_read(A.UC_ARM_REG_R12)",
    )
    source = _replace_once(
        source,
        "Thread(target=go, daemon=True)",
        "Thread(target=go, daemon=True, name=f'stack {stack}')",
    )
    source = _replace_once(
        source,
        "pc = u.reg_read(A.UC_ARM_REG_PC)\n                    if in_stub(pc)",
        "pc = stopped.pop() if stopped else u.reg_read(A.UC_ARM_REG_PC)\n"
        "                    if in_stub(pc)",
    )
    return source.replace("u.emu_start(pc, end, timeout=4000)", "u.emu_start(pc, end)")


core = _load("ihu_sim", "ihu-sim.py", _change_core)
tile = _load("ihu_tile_sim", "ihu-tile-sim.py", _change_tile)

# The simulated unit. The modules beside this one add or replace its methods. A method is found by
# its name: `waveOutWrite` answers the Windows function of that name, `n_connect` one of the network
# libraries, `q_…` one of Qt or of the head unit's own classes.
Unit = tile.TileSim
