# SPDX-License-Identifier: MIT
"""Events between threads, the loudspeaker, folders, memory, and whether the car drives."""

from __future__ import annotations

import os
import threading

from .base import Unit, core

WAIT_OBJECT_0 = 0
WAIT_TIMEOUT = 258
EVENT_SET = 3
ERROR_DIR_NOT_EMPTY = 145
WAVE_HEADER_DONE = 1
HU_INFO_DRIVING = 3
UNIT_TOTAL_MB = 512
ERROR_NOT_ENOUGH_MEMORY = 8


class Event:
    """A Windows event that resets itself."""

    def __init__(self) -> None:
        self.is_set = False

    def close(self) -> None:
        pass


def create_event(self, _security, _manual, _initial, _name, *_):
    return self.handle(Event())


def modify_event(self, handle, what, *_):
    self.handles[handle].is_set = what == EVENT_SET
    return 1


def wait_for_event(self, handle, milliseconds, *_):
    event, end = self.handles[handle], self.now() + milliseconds / 1000
    while not event.is_set:
        if self.now() >= end:
            return WAIT_TIMEOUT
        self.pump(min(0.002, max(0, end - self.now())))
    event.is_set = False
    return WAIT_OBJECT_0


def wave_out_write(self, _handle, header, _size, *_):
    """Plays one piece after the other, as a loudspeaker does."""
    data, length = self.r32(header), self.r32(header + 4)
    if self.car("stuck"):
        return 0
    last_end = getattr(self, "wave_end", 0)
    start = max(self.now(), last_end)
    if start - last_end > 0.001:
        print(f"sim: sound begins at {start:.3f}")
    self.wave_end = start + length / self.wave_rate
    self.waves.append((self.wave_end, header))
    if recording := os.environ.get("SOUND"):
        with open(recording, "ab") as file:
            file.write(core.struct.pack("<dII", start, self.wave_rate, length))
            file.write(self.rd(data, length))
    return 0


def wave_out_reset(self, *_):
    self.wave_end = 0
    for _, header in self.waves:
        self.w32(header + 16, self.r32(header + 16) | WAVE_HEADER_DONE)
    self.waves.clear()
    return 0


def remove_directory(self, name, *_):
    try:
        self.path(name).rmdir()
    except OSError:
        self.last_error = ERROR_DIR_NOT_EMPTY
        return 0
    return 1


# What the program may take in all; None: what the simulator has.
_program_memory: int | None = None


def set_program_memory(size: int) -> None:
    global _program_memory
    _program_memory = size


def _free_memory(self) -> int:
    if _program_memory is None:
        return core.HEAP_END - self.brk
    in_use = sum(self.blocks.values())
    return max(0, _program_memory - in_use)


_original_local_alloc = Unit.LocalAlloc


def local_alloc(self, flags, size, *_):
    is_large = size >= 1 << 16
    was_used_before = self.free.get(max(8, (size + 7) & ~7))
    if is_large and not was_used_before and size > _free_memory(self):
        print(f"sim: no memory for {size} bytes")
        self.last_error = ERROR_NOT_ENOUGH_MEMORY
        return 0
    return _original_local_alloc(self, flags, size)


def global_memory_status(self, status, *_):
    # size, percent in use, then each time total and free: of the unit, the page file, the program
    free = _free_memory(self)
    sizes = (UNIT_TOTAL_MB << 20, free, 0, 0, 1 << 30, free)
    self.wr(status + 4, core.struct.pack("<7I", 60, *sizes))


_original_add_callback = Unit.q_AddEventCallback_QVICIFHUInfo


def add_driving_callback(self, this, callback, *_):
    """Tells the program at the times of DRIVE_AT that the car drives or stands."""
    function = self.r32(self.r32(callback) + 8)

    def tell(drives: int) -> None:
        print(f"sim: the car {'drives' if drives else 'stands'}")
        self.todo.append((function, callback, HU_INFO_DRIVING * drives, 0xAB00 | drives, 0))

    for entry in filter(None, os.environ.get("DRIVE_AT", "").split(",")):
        second, drives = entry.split(":")
        timer = threading.Timer(max(0, float(second) - self.now()), tell, [int(drives)])
        timer.daemon = True
        timer.start()
    return _original_add_callback(self, this, callback)


def install() -> None:
    Unit.CreateEventW = create_event
    Unit.EventModify = modify_event
    Unit.WaitForSingleObject = wait_for_event
    Unit.waveOutWrite = wave_out_write
    Unit.waveOutReset = wave_out_reset
    Unit.RemoveDirectoryW = remove_directory
    Unit.LocalAlloc = local_alloc
    Unit.GlobalMemoryStatus = global_memory_status
    Unit.q_AddEventCallback_QVICIFHUInfo = add_driving_callback
