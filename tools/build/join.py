#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Puts the engine and the player, two ELF programs, behind the host, a Windows CE program.

    join.py HOST.exe [ENGINE.elf]                    prints the first free address behind them
    join.py HOST.exe ENGINE.elf PLAYER.elf OUT.exe   writes the joined program

The segments of the ELF programs become sections of the .exe at their own addresses, so the loader of
Windows CE puts them where they belong and nothing has to be moved at the start. For that, each
program must be linked for the address where the one before it ends: the build asks this script for it.

The host has a small table that begins with a mark (`engine_table` in src/host). The entry points of
the two programs are written into it.
"""

from __future__ import annotations

import struct
import sys
from dataclasses import dataclass
from pathlib import Path

PAGE = 0x1000

ELF_FIXED_ADDRESS = 2
ELF_MACHINE_ARM = 40
ELF_LOAD = 1
ELF_EXECUTE, ELF_WRITE = 1, 2

SECTION_CODE = 0x20
SECTION_DATA = 0x40
SECTION_EXECUTE = 0x20000000
SECTION_READ = 0x40000000
SECTION_WRITE = 0x80000000
SECTION_HEADER_SIZE = 40

TABLE_MARK = struct.pack("<II", 0x45474E45, 0x54415F45)  # "ENGE_AT"
SECTION_NAMES = ("web", "meb")  # engine, player


def round_up(size: int) -> int:
    return (size + PAGE - 1) & -PAGE


@dataclass
class Segment:
    address: int
    memory_size: int
    data: bytes
    flags: int


@dataclass
class Program:
    name: str
    entry: int
    segments: list[Segment]

    @property
    def end(self) -> int:
        last = self.segments[-1]
        return round_up(last.address + last.memory_size)


def read_elf(path: Path, expected_address: int) -> Program:
    file = path.read_bytes()
    kind, machine = struct.unpack_from("<HH", file, 16)
    entry, table = struct.unpack_from("<II", file, 24)
    (count,) = struct.unpack_from("<H", file, 44)
    if file[:5] != b"\x7fELF\x01" or kind != ELF_FIXED_ADDRESS or machine != ELF_MACHINE_ARM:
        raise SystemExit(f"{path} is not an ARM program with a fixed address")
    segments = []
    for i in range(count):
        kind, offset, address, _, file_size, memory_size, flags, _ = struct.unpack_from(
            "<8I", file, table + 32 * i
        )
        if kind == ELF_LOAD:
            segments.append(Segment(address, memory_size, file[offset : offset + file_size], flags))
    if segments[0].address != expected_address:
        raise SystemExit(
            f"{path} is linked for {segments[0].address:#x}, but its place is {expected_address:#x}"
        )
    return Program(path.name, entry, segments)


class Executable:
    """The host, a file in Microsoft's PE format, to which sections are added."""

    def __init__(self, path: Path) -> None:
        self.data = bytearray(path.read_bytes())
        self.header = self._u32(0x3C)
        self.optional_header = self.header + 24
        self.section_table = self.optional_header + self._u16(self.header + 20)
        self.section_count = self._u16(self.header + 6)
        self.image_base = self._u32(self.optional_header + 28)
        self.headers_size = self._u32(self.optional_header + 60)
        self.end = self.image_base + round_up(self._u32(self.optional_header + 56))

    def _u16(self, offset: int) -> int:
        return struct.unpack_from("<H", self.data, offset)[0]

    def _u32(self, offset: int) -> int:
        return struct.unpack_from("<I", self.data, offset)[0]

    def fill_table(self, programs: list[Program]) -> None:
        """Writes an entry address, a 1 and the end of each program, from the mark on."""
        place = self.data.find(TABLE_MARK)
        if place < 0 or self.data.find(TABLE_MARK, place + 1) >= 0:
            raise SystemExit("the host has no place for the entry points, or more than one")
        for index, program in enumerate(programs):
            struct.pack_into("<III", self.data, place + 12 * index, program.entry, 1, program.end)

    def add_section(self, name: str, segment: Segment) -> None:
        first = segment.address & -PAGE
        if first != self.end:
            raise SystemExit(f"a hole before {first:#x}")
        content = bytes(segment.address - first) + segment.data
        content += bytes(-len(content) % PAGE)
        size = segment.address - first + segment.memory_size

        kind = SECTION_READ
        kind |= SECTION_CODE | SECTION_EXECUTE if segment.flags & ELF_EXECUTE else SECTION_DATA
        kind |= SECTION_WRITE if segment.flags & ELF_WRITE else 0

        row = self.section_table + SECTION_HEADER_SIZE * self.section_count
        row_end = row + SECTION_HEADER_SIZE
        if row_end > self.headers_size or any(self.data[row:row_end]):
            raise SystemExit("no room for another section")
        address = first - self.image_base
        struct.pack_into(
            "<8sIIIIIIHHI",
            self.data,
            row,
            name.encode(),
            size,
            address,
            len(content),
            len(self.data),
            *(0, 0, 0, 0),
            kind,
        )
        self.data += content
        self.section_count += 1
        self.end = first + round_up(size)

    def save(self, path: Path) -> None:
        struct.pack_into("<H", self.data, self.header + 6, self.section_count)
        struct.pack_into("<I", self.data, self.optional_header + 56, self.end - self.image_base)
        path.write_bytes(self.data)


def join(host: Executable, programs: list[Path], out: Path) -> None:
    host.data += bytes(-len(host.data) % PAGE)
    joined, places = [], []
    for index, path in enumerate(programs):
        program = read_elf(path, host.end)
        for i, segment in enumerate(program.segments):
            host.add_section(f".{SECTION_NAMES[index]}{i}", segment)
        joined.append(program)
        places.append(f"{program.name} at {program.segments[0].address:#x}")
    host.fill_table(joined)
    host.save(out)
    memory = (host.end - host.image_base) / 1e6
    print(f"{out}: {len(host.data) / 1e6:.1f} MB, {memory:.1f} MB in memory; {', '.join(places)}")


def main(arguments: list[str]) -> None:
    paths = [Path(argument) for argument in arguments]
    if len(paths) == 1:
        print(hex(Executable(paths[0]).end))
    elif len(paths) == 2:
        print(hex(read_elf(paths[1], Executable(paths[0]).end).end))
    elif len(paths) == 4:
        join(Executable(paths[0]), paths[1:3], paths[3])
    else:
        raise SystemExit(__doc__)


if __name__ == "__main__":
    main(sys.argv[1:])
