#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Runs the engine of the head unit alone, without Windows CE, and counts its instructions.

    bare_engine.py STAGE_FOLDER URL STEP...

The engine (build/device/engine.elf) runs on an emulated Cortex-A9. That is slow, but the count is
the same every time. So it tells whether a change made the engine faster, which a clock on a busy
computer cannot. Only built-in pages (app://local/...) can be opened.

Steps:
    wait:MS        lets the page live
    tap:X,Y        a finger, down and up
    down:X,Y       a finger comes down; counts until the picture of it is there
    up:X,Y         the same for lifting it
    open           opens the address that a tap has asked for
    shot:FILE.png  saves the picture
    count          prints the average per picture since the last `count`, and the memory
    profile:N      prints the N functions that took most since the last `profile`

Environment: COUNT=1 counts, PROFILE=1 counts per function (needs llvm-nm), ELF=FILE takes another
engine.
"""

from __future__ import annotations

import bisect
import os
import struct
import subprocess
import sys
from pathlib import Path

import unicorn
from PIL import Image
from unicorn import arm_const as arm

ELF = Path(os.environ.get("ELF", "build/device/engine.elf"))
WIDTH, HEIGHT = 748, 856

PROGRAM, PROGRAM_SIZE = 0x300000, 0x600000
STACK, STACK_SIZE = 0x01000000, 0x100000
HEAP, HEAP_END = 0x02000000, 0x0C000000
# Calls to the host land here, one word for each function. The last word is where run() returns to.
HOST_CALLS, HOST_CALLS_SIZE = 0x0F000000, 0x1000
RETURN = HOST_CALLS + 0xF0
STACK_TOP = STACK + 0xFFF00

BX_LR = 0xE12FFF1E
NEON_ENABLE = 1 << 30
MAX_INSTRUCTIONS_FOR_PICTURE = 300_000_000

# The members of EngineHost and EngineApi in src/abi/engine_api.h, in their order
HOST_FUNCTIONS = [
    "alloc",
    "release",
    "log",
    "ticks",
    "utc",
    "random",
    "abort",
    "read_file",
    "write_file",
    "fetch",
    "navigate",
    "request_full_screen",
    "video_command",
    "video_state",
    "site_app_command",
    "site_apps_json",
    "cookies",
    "waiting_touch",
]
ENGINE_FUNCTIONS = [
    "start",
    "load",
    "resize",
    "hide",
    "touch",
    "tick",
    "draw",
    "fetch_done",
    "gunzip",
    "stats",
    "video_rect",
]


class BareEngine:
    def __init__(self, folder: Path) -> None:
        self.folder = folder
        self.now_ms = 0
        self.instructions = 0
        self.instructions_at: dict[int, int] = {}  # address of a block -> instructions run there
        self.pictures: list[tuple[int, int]] = []  # instructions for the page, for drawing
        self.wanted_page = (0, "")  # serial, address

        self._heap_end = HEAP
        self._sizes: dict[int, int] = {}
        self._free: dict[int, list[int]] = {}
        self.memory = self.most_memory = 0

        self.cpu = unicorn.Uc(unicorn.UC_ARCH_ARM, unicorn.UC_MODE_ARM)
        self._prepare_cpu()
        entry = self._load_program()
        self._count_instructions()
        host = self.alloc(4 * len(HOST_FUNCTIONS))
        for i in range(len(HOST_FUNCTIONS)):
            self.cpu.mem_write(host + 4 * i, struct.pack("<I", HOST_CALLS + 4 * i))
        api = self.call(entry, host)
        table = self.cpu.mem_read(api, 4 * len(ENGINE_FUNCTIONS))
        self.api = dict(
            zip(ENGINE_FUNCTIONS, struct.unpack(f"<{len(ENGINE_FUNCTIONS)}I", table), strict=True)
        )
        self.pixels = self.alloc(WIDTH * HEIGHT * 2)
        self.changed_lines = self.alloc(8)

    # ---- the processor ----

    def _prepare_cpu(self) -> None:
        cpu = self.cpu
        cpu.ctl_set_cpu_model(arm.UC_CPU_ARM_CORTEX_A9)
        cpu.mem_map(PROGRAM, PROGRAM_SIZE)
        cpu.mem_map(STACK, STACK_SIZE)
        cpu.mem_map(HEAP, HEAP_END - HEAP)
        cpu.mem_map(HOST_CALLS, HOST_CALLS_SIZE)
        access = cpu.reg_read(arm.UC_ARM_REG_C1_C0_2)
        cpu.reg_write(arm.UC_ARM_REG_C1_C0_2, access | 0xF << 20)
        cpu.reg_write(arm.UC_ARM_REG_FPEXC, NEON_ENABLE)
        cpu.mem_write(HOST_CALLS, struct.pack("<I", BX_LR) * 64)
        cpu.hook_add(
            unicorn.UC_HOOK_CODE, self._answer_host_call, begin=HOST_CALLS, end=HOST_CALLS + 0xFF
        )

    def _load_program(self) -> int:
        elf = ELF.read_bytes()
        entry, table = struct.unpack_from("<II", elf, 24)
        (count,) = struct.unpack_from("<H", elf, 44)
        for i in range(count):
            kind, offset, address, _, size = struct.unpack_from("<5I", elf, table + 32 * i)
            if kind == 1:
                self.cpu.mem_write(address, elf[offset : offset + size])
        return entry

    def _count_instructions(self) -> None:
        by_block = "PROFILE" in os.environ
        if not by_block and "COUNT" not in os.environ:
            return

        def count(_cpu, address, size, _data):
            self.instructions += size // 4
            if by_block:
                self.instructions_at[address] = self.instructions_at.get(address, 0) + size // 4

        self.cpu.hook_add(unicorn.UC_HOOK_BLOCK, count)

    def _where(self) -> str:
        names = {"pc": arm.UC_ARM_REG_PC, "lr": arm.UC_ARM_REG_LR, "sp": arm.UC_ARM_REG_SP}
        return " ".join(f"{name} {self.cpu.reg_read(reg):#x}" for name, reg in names.items())

    def call(self, function: int, *arguments: int) -> int:
        """Calls a function of the engine. The fifth argument and later ones go onto the stack."""
        cpu = self.cpu
        for i, value in enumerate((*arguments, 0, 0, 0, 0)[:4]):
            cpu.reg_write(arm.UC_ARM_REG_R0 + i, value & 0xFFFFFFFF)
        cpu.reg_write(arm.UC_ARM_REG_SP, STACK_TOP)
        cpu.reg_write(arm.UC_ARM_REG_LR, RETURN)
        for i, value in enumerate(arguments[4:]):
            cpu.mem_write(STACK_TOP + 4 * i, struct.pack("<I", value & 0xFFFFFFFF))
        try:
            cpu.emu_start(function, RETURN)
        except unicorn.UcError as error:
            raise SystemExit(f"fault: {error} {self._where()}") from error
        return cpu.reg_read(arm.UC_ARM_REG_R0)

    # ---- memory ----

    def alloc(self, size: int) -> int:
        size = (size + 15) & ~7
        if self._free.get(size):
            place = self._free[size].pop()
        else:
            place = self._heap_end
            self._heap_end += size
            if self._heap_end > HEAP_END:
                raise SystemExit("the engine has used up the memory")
        self.cpu.mem_write(place, bytes(size))
        self._sizes[place] = size
        self.memory += size
        self.most_memory = max(self.most_memory, self.memory)
        return place

    def store(self, data: bytes) -> int:
        place = self.alloc(len(data) + 1)
        self.cpu.mem_write(place, data)
        return place

    def text(self, place: int) -> str:
        data = b""
        while b"\0" not in data:
            data += self.cpu.mem_read(place + len(data), 64)
        return data.split(b"\0")[0].decode("utf-8", "replace")

    # ---- the host: one method for each member of EngineHost that does something ----

    def _answer_host_call(self, cpu, address, *_):
        index = (address - HOST_CALLS) // 4
        if index >= len(HOST_FUNCTIONS):
            cpu.emu_stop()
            return
        arguments = [cpu.reg_read(arm.UC_ARM_REG_R0 + i) for i in range(4)]
        answer = getattr(self, f"_host_{HOST_FUNCTIONS[index]}", lambda *_: 0)(*arguments)
        if answer is not None:
            cpu.reg_write(arm.UC_ARM_REG_R0, answer & 0xFFFFFFFF)

    def _host_alloc(self, size, *_):
        return self.alloc(size)

    def _host_release(self, place, *_):
        if place:
            size = self._sizes.pop(place)
            self.memory -= size
            self._free.setdefault(size, []).append(place)

    def _host_log(self, text, *_):
        count = f" [{self.instructions / 1e6:.2f} M]" if self.instructions else ""
        print(f" | {self.text(text)[:300]}{count}")

    def _host_ticks(self, *_):
        return 1000 + self.now_ms

    def _host_utc(self, to, *_):
        self.cpu.mem_write(to, struct.pack("<q", 1_798_000_000_000 + self.now_ms))

    def _host_random(self, to, size, *_):
        self.cpu.mem_write(to, bytes((i * 73 + 41) & 255 for i in range(size)))  # always the same

    def _host_abort(self, *_):
        raise SystemExit(f"the engine stops: {self._where()}")

    def _host_read_file(self, name, size, *_):
        file = self.folder / self.text(name)
        data = file.read_bytes() if file.is_file() else b""
        self.cpu.mem_write(size, struct.pack("<I", len(data)))
        return self.store(data) if file.is_file() else 0

    def _host_write_file(self, *_):
        return 1

    def _host_navigate(self, url, serial, *_):
        self.wanted_page = serial, self.text(url)
        print(f" | open {self.wanted_page[1]}")

    # ---- what a person does ----

    def load(self, url: str) -> None:
        path = url.split("local/")[1].split("#")[0].split("?")[0]
        page = (self.folder / "web" / path).read_bytes()
        before = self.instructions
        serial = self.wanted_page[0]
        self.call(
            self.api["load"], serial, self.store(url.encode()), self.store(page), len(page), 0
        )
        print(f"load: {(self.instructions - before) / 1e6:.1f} M instructions")

    def run(self, milliseconds: int) -> None:
        end = self.now_ms + milliseconds
        while self.now_ms < end:
            before = self.instructions
            wait = self.call(self.api["tick"])
            wait = wait - (1 << 32) if wait >> 31 else wait
            ticked = self.instructions
            has_drawn = self.call(
                self.api["draw"], self.pixels, WIDTH, self.changed_lines, self.changed_lines + 4
            )
            if has_drawn:
                self.pictures.append((ticked - before, self.instructions - ticked))
                self.now_ms += 40  # about what the unit needs to show it
            else:
                self.now_ms += max(1, min(16, wait))

    def touch(self, kind: int, x: int, y: int) -> None:
        self.call(self.api["touch"], kind, x, y)

    def touch_until_picture(self, kind: int, x: int, y: int) -> int:
        before, count = self.instructions, len(self.pictures)
        self.touch(kind, x, y)
        while len(self.pictures) == count:
            if self.instructions - before > MAX_INSTRUCTIONS_FOR_PICTURE:
                break
            self.run(1)
        return self.instructions - before

    def save_picture(self, path: str) -> None:
        data = bytes(self.cpu.mem_read(self.pixels, WIDTH * HEIGHT * 2))
        Image.frombuffer("RGB", (WIDTH, HEIGHT), data, "raw", "BGR;16", 0, 1).save(path)


def print_profile(engine: BareEngine, rows: int) -> None:
    listing = subprocess.run(
        ["llvm-nm", "-n", "-C", str(ELF)], capture_output=True, text=True, check=True
    ).stdout
    entries = [line.split(None, 2) for line in listing.splitlines()]
    functions = [(int(e[0], 16), e[2]) for e in entries if len(e) == 3 and e[1] in "tTwW"]
    starts = [address for address, _ in functions]
    sums: dict[str, int] = {}
    for address, count in engine.instructions_at.items():
        name = functions[bisect.bisect(starts, address) - 1][1][:100]
        sums[name] = sums.get(name, 0) + count
    total = sum(sums.values()) or 1
    print(f"-- {total / 1e6:.1f} M instructions")
    for name, count in sorted(sums.items(), key=lambda item: -item[1])[:rows]:
        print(f"{count / 1e6:8.2f} M {100 * count / total:5.1f} %  {name}")
    engine.instructions_at.clear()


def print_count(engine: BareEngine) -> None:
    if count := len(engine.pictures):
        page = sum(page for page, _ in engine.pictures) / count / 1e6
        drawing = sum(drawing for _, drawing in engine.pictures) / count / 1e6
        print(f"{count} pictures; each: page {page:.2f} M, drawing {drawing:.2f} M instructions")
    print(f"memory {engine.memory / 1e6:.1f} MB, most {engine.most_memory / 1e6:.1f} MB")
    engine.pictures = []


def do_step(engine: BareEngine, step: str) -> None:
    name, _, value = step.partition(":")
    if name == "wait":
        engine.run(int(value))
    elif name == "tap":
        x, y = map(int, value.split(","))
        for kind in (1, 0):
            engine.touch(kind, x, y)
            engine.run(40)
    elif name in ("down", "up"):
        x, y = map(int, value.split(","))
        count = engine.touch_until_picture(int(name == "down"), x, y)
        print(f"{step}: {count / 1e6:.2f} M instructions until its picture")
    elif name == "open":
        engine.load(engine.wanted_page[1])
    elif name == "shot":
        engine.save_picture(value)
    elif name == "count":
        print_count(engine)
    elif name == "profile":
        print_profile(engine, int(value or 16))
    else:
        raise SystemExit(f"unknown step {step!r}")


def main() -> None:
    if len(sys.argv) < 3:
        raise SystemExit(__doc__)
    folder, url, *steps = sys.argv[1:]
    engine = BareEngine(Path(folder))
    engine.call(engine.api["start"], WIDTH, HEIGHT, 0, 1)
    print(f"start: {engine.instructions / 1e6:.1f} M instructions")
    engine.load(url)
    for step in steps:
        do_step(engine, step)


if __name__ == "__main__":
    main()
