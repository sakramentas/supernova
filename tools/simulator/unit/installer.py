# SPDX-License-Identifier: MIT
"""A stand-in for QtArbiter, the head unit's installer of apps.

The real one answers nobody. What it does can be seen on the drives only: it unpacks the package in
its working folder, moves it into place, adds the icons and deletes the package. This one does the
same, checks everything that it is given, and can misbehave. The names for INSTALL= are explained in
simulate.py.
"""

from __future__ import annotations

import re
import shutil
import threading
import time
import zipfile
from pathlib import Path

from .base import Unit, core

UPDATE, INSTALL, REMOVE = range(3)  # IPI_QTARBITER_INSTALL_TYPE
NOTIFY = (
    "?NotifyInstall@IPI_QtArbiter@@SA?AW4IPI_RESULT@@W4IPI_QTARBITER_INSTALL_TYPE@@"
    "UIPI_QTARBITER_INSTALL_INFO@@@Z"
)
IPI_BUSY = 5
ERROR_DISK_FULL = 112
ICON_SIZES = {"app_pane.png": 84, "icon.png": 84, "mini.png": 80, "tile.png": 176}
EXTERNAL_INTERFACE_SIZE = 0x600


def _expect(condition: bool, message: str) -> None:
    if not condition:
        raise ValueError(message)


def _read_manifest(path: Path) -> dict[str, str]:
    lines = path.read_text(encoding="utf-16").split("\n")
    return dict(line.split(" = ", 1) for line in lines if " = " in line)


class Installer:
    def __init__(self, unit, behaviour: str) -> None:
        self.unit = unit
        self.root: Path = unit.root
        self.behaviour = behaviour

    def say(self, text: str) -> None:
        print(f"sim: QtArbiter {text}", flush=True)

    def order(self, what: int, number: str, package: str) -> None:
        if not re.fullmatch(r"0x000000[0-9A-F]{2}", number):
            self.unit.problem(f"QtArbiter got the number {number!r}")
        self.say(f"got the request {what} for {number} {package!r}")
        threading.Thread(target=self._work, args=(what, number, package), daemon=True).start()

    def _work(self, what: int, number: str, package: str) -> None:
        try:
            time.sleep(0.4)
            if self.behaviour == "silent":
                return
            if what == REMOVE:
                self._remove(number)
            else:
                self._install(what, number, self.root.joinpath(*package.strip("\\").split("\\")))
        except Exception as error:  # the simulator reports it as a problem of the program
            self.unit.problem(f"QtArbiter: {type(error).__name__}: {error}")

    def _icons(self, number: str) -> list[Path]:
        return [
            self.root / "SD/Qt" / folder / f"{number}001.png" for folder in ("APPICON", "OTAICON")
        ]

    def _remove(self, number: str) -> None:
        shutil.rmtree(self.root / "HDD3/Qt" / number)
        for icon in self._icons(number):
            icon.unlink(missing_ok=True)
        self.say(f"took {number} away")

    def _check(self, folder: Path, number: str) -> dict[str, str]:
        manifest = _read_manifest(folder / "ManifestFile.ini")
        _expect(int(manifest["PackageID"], 0) == int(number, 0), "another number in the manifest")
        program = folder / manifest["ViewProcessName"].strip('"')
        _expect(program.read_bytes()[:2] == b"MZ", "no program of that name")
        for name, size in ICON_SIZES.items():
            width_and_height = core.struct.unpack(">2I", (folder / name).read_bytes()[16:24])
            _expect(width_and_height == (size, size), f"{name} has a wrong size")
        return manifest

    def _install(self, what: int, number: str, package: Path) -> None:
        home = self.root / "HDD3/Qt" / number
        working_folder = self.root / "HDD7/Qt" / number
        is_update = what == UPDATE
        _expect(home.exists() == is_update, "new and there already, or old and not there")
        _expect(not is_update or (home / "data").is_dir(), "an update without a data folder")

        working_folder.mkdir(parents=True)
        with zipfile.ZipFile(package) as archive:
            _expect(archive.testzip() is None, "a damaged package")
            archive.extractall(working_folder)
        manifest = self._check(working_folder, number)
        time.sleep(1.2)
        if self.behaviour == "back":
            shutil.rmtree(working_folder)
            self.say("undid it")
            return

        shutil.rmtree(home / "app", ignore_errors=True)
        (home / "data").mkdir(parents=True, exist_ok=True)
        shutil.move(working_folder, home / "app")
        if self.behaviour != "no-pictures":
            for icon in self._icons(number):
                icon.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy(home / "app/app_pane.png", icon)
        package.unlink()
        count = len(list((home / "app").rglob("*")))
        self.say(f"installed {number}: {manifest['ApplicationName']}, {count} files")


def _construct_text(self, this, text, *_):
    """The constructor of NString, the unit's own string class."""
    data = (self.wstr(text) + "\0").encode("utf-16-le")
    copy = self.alloc(len(data))
    self.wr(copy, data)
    self.w32(this, copy)
    self.w32(this + 4, len(data) // 2 - 1)
    return this


def _construct_interface(self, this, *_):
    self.wr(this, b"\1" * EXTERNAL_INTERFACE_SIZE)
    self.external_interface = this
    return this


def _limit_disk() -> None:
    """There is no room for the program of a site app."""
    original = Unit.WriteFile

    def write_file(self, handle, buffer, size, written, *_):
        file = self.handles[handle]
        if "/Qt/0x000000F" in str(getattr(file, "name", "")) and file.tell() > 200_000:
            self.last_error = ERROR_DISK_FULL
            self.w32(written, 0)
            return 0
        return original(self, handle, buffer, size, written)

    Unit.WriteFile = write_file


def install(behaviour: str) -> None:
    def notify_install(self, what, info, *_):
        if not getattr(self, "external_interface", 0):
            raise core.SimError("NotifyInstall without an IPI_ExternalInterface")
        number, package = (self.wstr(self.r32(info + offset)) for offset in (0, 8))
        while behaviour == "hang":
            self.pump(0.01)
        if behaviour.startswith("refuse"):
            return IPI_BUSY
        Installer(self, behaviour).order(what, number, package)
        return 0

    functions = {
        ("nstandardlib.dll", "??0NString@@QAA@PB_W@Z"): _construct_text,
        ("ipilib.dll", NOTIFY): notify_install,
        ("ipilib.dll", "?GetInstance@IPI_ExternalInterface@@KAPAV1@XZ"): lambda self, *_: getattr(
            self, "external_interface", 0
        ),
        ("ipilib.dll", "??_FIPI_ExternalInterface@@QAAXXZ"): _construct_interface,
    }
    original_find = Unit.find

    def find(self, library, name):
        function = functions.get((library, name))
        if function:
            return lambda *arguments: function(self, *arguments)
        return original_find(self, library, name)

    Unit.find = find
    if behaviour == "refuse-full":
        _limit_disk()
