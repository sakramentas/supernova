# SPDX-License-Identifier: MIT
"""Threads that end themselves, and what Windows CE does when one of them fails.

A program may ask to be told about its own faults (AddVectoredExceptionHandler) and then go on at
another place. Only threads that the program has started are supported.
"""

from __future__ import annotations

import os
import struct
import threading

from .base import Unit, core

ACCESS_VIOLATION = 0xC0000005
GO_ON = 0xFFFFFFFF
STATE_THUMB = 1 << 5

# The threads tell themselves apart by the stack that they ask for.
ENGINE_STACK = 1 << 20
PLAYER_STACK = 512 << 10

A = core.A
REGISTERS = [getattr(A, f"UC_ARM_REG_R{i}") for i in range(13)]
REGISTERS += [A.UC_ARM_REG_SP, A.UC_ARM_REG_LR, A.UC_ARM_REG_PC, A.UC_ARM_REG_CPSR]
KEPT_BY_FUNCTIONS = [getattr(A, f"UC_ARM_REG_R{i}") for i in range(4, 12)]
NOWHERE = 0xDEAD0000


def exit_thread(self, _code, *_):
    print("sim: a thread ends itself")
    return 0


def add_handler(self, _first, handler, *_):
    self.exception_handler = handler
    return 1


_original_on_fault = Unit.on_fault


def on_fault(self, cpu, access, address, size, value, user):
    """Leaves faults that the program may handle to `handled`. An error that is written down, even
    for a moment, ends all other threads."""
    if threading.get_ident() != self.gui and getattr(self, "exception_handler", 0):
        print(f"sim: access violation at {address:#x}")
        return False
    return _original_on_fault(self, cpu, access, address, size, value, user)


def handled(self, cpu) -> bool:
    """After a fault: asks the program's handler, as Windows CE does. Returns whether it goes on."""
    handler = getattr(self, "exception_handler", 0)
    if not handler:
        return False
    state = [cpu.reg_read(register) for register in REGISTERS]
    program_counter = state[15]
    print(f"sim: a fault at {program_counter:#x}; the program's handler is asked")
    context = (state[13] - 0x200) & ~7
    record, pointers = context - 0x40, context - 0x48
    self.wr(context, struct.pack("<18I", 0, *state))
    self.wr(record, struct.pack("<5I", ACCESS_VIOLATION, 0, 0, program_counter, 0))
    self.wr(pointers, struct.pack("<2I", record, context))
    end = core.STUBS + 0xFFFC
    cpu.reg_write(A.UC_ARM_REG_SP, pointers)
    cpu.reg_write(A.UC_ARM_REG_LR, end)
    cpu.reg_write(A.UC_ARM_REG_R0, pointers)
    try:
        cpu.emu_start(handler, end)
    except core.UcError as error:
        print(f"sim: the handler fails as well: {error}")
        return False
    if cpu.reg_read(A.UC_ARM_REG_R0) != GO_ON:
        return False
    for register, value in zip(
        REGISTERS, struct.unpack("<17I", self.rd(context + 4, 68)), strict=True
    ):
        if register != A.UC_ARM_REG_PC:
            cpu.reg_write(register, value)
    counter = self.r32(context + 64)
    is_thumb = self.r32(context + 68) & STATE_THUMB
    cpu.reg_write(A.UC_ARM_REG_PC, counter | (1 if is_thumb else 0))
    return True


def _damage(name: str, stack: int, times: list[float]) -> None:
    """At these times the thread finds rubbish where it had pointers, as after a mistake."""
    original = Unit.on_stub

    def on_stub(self, cpu, address, size, user):
        original(self, cpu, address, size, user)
        is_meant = threading.current_thread().name == f"stack {stack}"
        if times and is_meant and self.now() >= times[0]:
            times.pop(0)
            print(f"sim: the {name} loses its pointers")
            for register in KEPT_BY_FUNCTIONS:
                cpu.reg_write(register, NOWHERE)

    Unit.on_stub = on_stub


def install() -> None:
    Unit.ExitThread = exit_thread
    Unit.AddVectoredExceptionHandler = add_handler
    Unit.handled = handled
    Unit.on_fault = on_fault
    for name, stack in (("engine", ENGINE_STACK), ("player", PLAYER_STACK)):
        if times := os.environ.get(f"{name.upper()}_FAULT_AT"):
            _damage(name, stack, sorted(float(second) for second in times.split(",")))
