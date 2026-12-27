#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Runs the package through typical situations on the simulated head unit.

    make package
    deps/venv/bin/python tools/simulator/scenarios.py [NAME...]

Each scenario starts with fresh drives, and passes only if its effect was seen: "0 problems" alone
also comes out when a tap has missed its button. They run one after the other, because the
simulator measures time; all of them take about eight minutes. Logs, pictures and drives of each are
in out/scenarios/NAME.

Most scenarios open https://packagist.org, one https://hackage.haskell.org.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import urllib.parse
import zipfile
from collections.abc import Callable
from dataclasses import dataclass, field
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "out/scenarios"
BROWSER = 0xE3
FIRST_SITE_APP = 0xF0
SITE = "https://packagist.org/"

# On a slow or busy computer everything takes longer: SLOWER=2 doubles all times.
SLOWER = float(os.environ.get("SLOWER", "1"))

# a15: the processor of an IHU 3.2. a9: the older one of an IHU 3.0.
CPU = os.environ.get("CPU", "a15")

# What the head unit says about the app's place on the screen.
CLOSED, OPEN_TILE, FULL_SCREEN = 2, 3, 4


@dataclass
class Unit:
    """The drives of a simulated head unit, and what has happened on it."""

    folder: Path
    log: str = ""

    @property
    def drives(self) -> Path:
        return self.folder / "drives"

    def app(self, number: int) -> Path:
        return self.drives / f"HDD3/Qt/0x{number:08X}"

    def install(self, number: int, package: Path) -> None:
        app = self.app(number)
        shutil.rmtree(app / "app", ignore_errors=True)
        for folder in (app / "app", app / "data"):
            folder.mkdir(parents=True, exist_ok=True)
        for folder in ("SD/Qt/APPICON", "SD/Qt/OTAICON", "HDD7/Qt"):
            (self.drives / folder).mkdir(parents=True, exist_ok=True)
        with zipfile.ZipFile(package) as archive:
            archive.extractall(app / "app")

    def write_storage(self, values: dict[str, object]) -> None:
        """localStorage of the browser's own pages."""
        text = json.dumps({key: json.dumps(value) for key, value in values.items()})
        (self.app(BROWSER) / "data/storage.json").write_text(text)


@dataclass
class Scenario:
    what: str
    seconds: float
    taps: list[tuple[float, int, int]] = field(default_factory=list)  # second, x, y on the screen
    environment: dict[str, str] = field(default_factory=dict)
    site: str = ""  # runs an app of this site instead of the browser
    prepare: Callable[[Unit], None] = lambda unit: None
    opens_with: int = FULL_SCREEN
    # second, state: the hardware button makes it 2, CLOSED
    states: tuple[tuple[float, int], ...] = ()
    ends_with: int = 0  # the program's exit code
    log_has: tuple[str, ...] = ()  # in what the simulator and the program say
    log_has_not: tuple[str, ...] = ()
    files: tuple[str, ...] = ()  # on the drives
    no_files: tuple[str, ...] = ()
    texts: dict[str, str] = field(default_factory=dict)  # a file on the drives, what is in it
    colors: dict[tuple[int, int], tuple[int, int, int]] = field(default_factory=dict)  # at the end


def make_site_package(folder: Path, number: int, part: str, site: str = SITE) -> Path:
    package = folder / f"{number:X}.zip"
    options = ["--site", site, "--name", "Site", "--id", hex(number), "--part", part]
    subprocess.run(
        [sys.executable, ROOT / "tools/build/package.py", package, *options],
        cwd=ROOT,
        check=True,
        stdout=subprocess.DEVNULL,
    )
    return package


def offer_site(unit: Unit) -> None:
    """The first tile of the start page leads to the page that saves the site as an app."""
    about = {"url": SITE, "title": "Packagist", "names": [], "icons": [], "colour": "#f28d1a"}
    page = "app://local/save-site.html?" + urllib.parse.quote(json.dumps(about))
    unit.write_storage({"quick-access": [{"url": page, "title": "Save", "icon": "globe"}]})


def old_site_app(unit: Unit) -> None:
    """An app that Supernova's predecessor has made. Somebody is signed in there."""
    number = FIRST_SITE_APP
    unit.install(number, make_site_package(unit.folder, number, "99000240AA"))
    app = unit.app(number)
    manifest = app / "app/ManifestFile.ini"
    text, count = re.subn(
        r"(ApplicationVersion\s*=\s*)\d+", r"\g<1>1", manifest.read_bytes().decode("utf-16")
    )
    assert count == 1, "the manifest has no version"
    manifest.write_bytes(text.encode("utf-16"))
    (app / "app/origin.txt").write_text(
        "Sensus Web made this app from a site. It may take it away again."
    )
    (app / "data/storage.json").write_text('{"signed": "in"}')


BUSY_PAGE = """<!DOCTYPE html><title>Busy</title><h1>A page that never rests</h1>
<p>Its script works without an end, again and again.</p>
<script>setInterval(() => { for (;;); }, 50)</script>"""


def busy_page(unit: Unit) -> None:
    """The first tile of the start page leads to a page that never rests."""
    (unit.app(BROWSER) / "app/web/demos/busy.html").write_text(BUSY_PAGE)
    tile = {"url": "app://local/demos/busy.html", "title": "Busy", "icon": "globe"}
    unit.write_storage({"quick-access": [tile]})


# Scripts have little to do here, but every word needs a place on the page.
LARGE_PAGE = (
    "<!DOCTYPE html><title>Large</title><h1>Too many words</h1><p>" + "many words " * 15000 + "</p>"
)


def large_page(unit: Unit) -> None:
    """The first tile of the start page leads to a page that is too large for the unit."""
    (unit.app(BROWSER) / "app/web/demos/large.html").write_text(LARGE_PAGE)
    tile = {"url": "app://local/demos/large.html", "title": "Large", "icon": "globe"}
    unit.write_storage({"quick-access": [tile]})


def muted_film(unit: Unit) -> None:
    (unit.app(0xE4) / "app/web/demos/muted.html").write_text(
        "<!DOCTYPE html><title>Muted</title><h1>A film without sound</h1>"
        "<video src=sample.mp4 muted controls loop width=640></video>"
    )


FIRST_TILE = (110, 690)
SAVE_BUTTON = (384, 492)
FAVORITES_TAB = (295, 872)
LEFT_OF_FAVORITES_ICON, ACTIVE_PILL = (260, 863), (42, 32, 57)
MENU_OF_FIRST_APP = (706, 232)
FIRST_ACTION = (204, 315)
HOME_BUTTON = (125, 87)
RELOAD_BUTTON = (659, 87)
MUTED_FILM = (338, 362)
HIDE_BUTTON = (717, 87)
MENU_BUTTON = (651, 87)  # in a site app
ZOOM_IN = (680, 728)
DESKTOP_VIEW = (680, 802)
PAGE_IS_THERE = r"paint \d+; [1-9]\d{2,} nodes"
NEW_APP = f"HDD3/Qt/0x{FIRST_SITE_APP:08X}/app"
MAKE_AN_APP = {
    "seconds": 32,
    "taps": [(9, *FIRST_TILE), (19, *SAVE_BUTTON)],
    "prepare": offer_site,
}
INSTALLED = (f"{NEW_APP}/site-f0.exe", f"{NEW_APP}/web/media.js", "SD/Qt/APPICON/0x000000F0001.png")

SCENARIOS = {
    "start": Scenario(
        "the start page, then the Favorites tab; the app's icon was lost and comes back",
        seconds=11,
        taps=[(7, *FAVORITES_TAB)],
        log_has=(r"\[host\] first frame", r"\[web\] ms: "),
        files=("SD/Qt/APPICON/0x000000E3001.png", "SD/Qt/OTAICON/0x000000E3001.png"),
    ),
    "open-tile": Scenario(
        "opens as a tile, as in a car, then in full: the tabs are there and work",
        seconds=13,
        opens_with=OPEN_TILE,
        states=((6, FULL_SCREEN),),
        taps=[(9, *FAVORITES_TAB)],
        log_has=(r"(?s)place .*state 3.*place .*state 4",),
        colors={LEFT_OF_FAVORITES_ICON: ACTIVE_PILL},
    ),
    "site": Scenario(
        "a site from the internet as an app",
        site=SITE,
        seconds=30,
        log_has=(r"\[net\] status 200", PAGE_IS_THERE),
    ),
    "hide-toolbar": Scenario(
        "the arrow in the toolbar of a site app hides it, and the choice is kept",
        site="https://hackage.haskell.org/",  # small: a large one keeps the engine busy for long
        seconds=20,
        taps=[(14, *HIDE_BUTTON)],
        log_has=(r"\[web\] ms: ",),
        files=("HDD3/Qt/0x000000E4/data/toolbar.txt",),
    ),
    "menu": Scenario(
        "the menu makes the page larger and asks for the one for computers",
        site="https://hackage.haskell.org/",
        seconds=30,
        taps=[(12, *MENU_BUTTON), (14, *ZOOM_IN), (18, *DESKTOP_VIEW)],
        log_has=(r"(?s)\[net\] status 200.*\[net\] status 200",),
        texts={"HDD3/Qt/0x000000E4/data/site-settings.txt": "hackage.haskell.org 110 desktop\n"},
    ),
    "video": Scenario(
        "the bundled film with sound, while the car is parked and then drives",
        site="app://local/demos/sample.mp4",
        seconds=13,
        environment={"DRIVE_AT": "9:1"},
        log_has=(
            r"video h264 640 x 360",
            r"audio aac",
            r"the app is heard",
            r"sound begins",
            r"the car drives",
        ),
    ),
    "radio": Scenario(
        "a call takes the car's sound: the film pauses, and goes on after it",
        site="app://local/demos/sample.mp4",
        seconds=17,
        environment={"CAR_SOUND_AT": "8:0,12:1"},
        log_has=(
            r"(?s)takes its sound away.*sound is closed.*gives its sound back.*the app is heard",
            r"(?s)somebody else gets the car's sound.*the car's sound is back.* playing 1",
        ),
    ),
    "sound-refused": Scenario(
        "the unit does not give its sound: the film runs all the same",
        site="app://local/demos/sample.mp4",
        seconds=13,
        environment={"CAR_SOUND": "refuse"},
        log_has=(r"it is ours: 0", r"NOT heard", r"\[video\] [1-9][0-9.]* of 20 s.* playing 1"),
    ),
    "silent-film": Scenario(
        "a page with a muted film: the radio is left alone",
        site="app://local/demos/muted.html",
        seconds=15,
        taps=[(6, *MUTED_FILM)],
        prepare=muted_film,
        log_has=(r"\[video\] [1-9][0-9.]* of 20 s.* playing 1",),
        log_has_not=(r"asks for the",),
    ),
    "install": Scenario(
        "makes an app of a site; the unit's installer does its work",
        **MAKE_AN_APP,
        log_has=(r"QtArbiter installed 0x000000F0", r"ends with 3, 0"),
        files=INSTALLED,
    ),
    "install-refused": Scenario(
        "the same, but the unit's installer refuses: the browser puts the files there itself",
        **MAKE_AN_APP,
        environment={"INSTALL": "refuse"},
        log_has=(r"ends with 4, ",),
        files=INSTALLED,
    ),
    "install-disk-full": Scenario(
        "the same, and there is no room: nothing half-done may stay",
        **MAKE_AN_APP,
        environment={"INSTALL": "refuse-full"},
        log_has=(r"order 1 for 0xf0 ends with ",),
        no_files=(NEW_APP,),
    ),
    "update": Scenario(
        "a site app from an older version gets the new one and keeps its data",
        seconds=38,
        taps=[
            (7, *FAVORITES_TAB),
            (11, *MENU_OF_FIRST_APP),
            (14, *FIRST_ACTION),
            (25, *SAVE_BUTTON),
        ],
        prepare=old_site_app,
        log_has=(r"QtArbiter got the request 0 for 0x000000F0", r"order 3 for 0xf0 ends with 3, 0"),
        files=(*INSTALLED[:2], "HDD3/Qt/0x000000F0/data/storage.json"),
    ),
    "busy-page": Scenario(
        "the hardware button, and then Home, while a page keeps the engine busy",
        seconds=26,
        prepare=busy_page,
        taps=[(7, *FIRST_TILE), (20, *HOME_BUTTON)],
        states=((12, CLOSED), (16, FULL_SCREEN)),
        log_has=(
            r"sim: thread priority 7",  # the engine gives way to everything in the unit
            r"(?s)\[host\] hidden.*\[host\] shown",
            r"(?s)(a new world.*){3}",  # the start page, the busy one, the start page
        ),
    ),
    "tabs-after-busy-page": Scenario(
        "leave a busy page, go home, shrink the tile and select Favorites after expanding it",
        seconds=41,
        prepare=busy_page,
        taps=[(7, *FIRST_TILE), (20, *HOME_BUTTON), (36, *FAVORITES_TAB)],
        states=((12, CLOSED), (16, FULL_SCREEN), (27, OPEN_TILE), (32, FULL_SCREEN)),
        log_has=(
            # Favorites changes the fragment of Home. Its selected tab is checked in pixels.
            r"(?s)a new world.*a new world.*\[host\] hidden.*\[host\] shown"
            r".*a new world.*place .*state 3.*place .*state 4",
        ),
        colors={LEFT_OF_FAVORITES_ICON: ACTIVE_PILL},
    ),
    "large-page": Scenario(
        "a page needs more memory than there is: only the page is lost, and the button works",
        seconds=50,
        prepare=large_page,
        environment={"UNIT": "small"},
        taps=[(7, *FIRST_TILE), (44, *HOME_BUTTON)],
        states=((32, CLOSED), (36, FULL_SCREEN)),
        log_has=(
            r"\[sys\] no memory for",
            r"start anew: .*out of memory",
            r"(?s)start anew.*the engine is up.*\[host\] hidden.*\[host\] shown",
            r"(?s)start anew.*(a new world.*){2}",  # the explanation, the start page
        ),
    ),
    "engine-fault": Scenario(
        "mistakes in the engine, the second one while it is hidden: it starts anew each time",
        seconds=34,
        environment={"ENGINE_FAULT_AT": "8,20"},
        states=((14, CLOSED), (26, FULL_SCREEN)),
        taps=[(12, *HOME_BUTTON), (31, *HOME_BUTTON)],
        log_has=(
            r"start anew: .*fault 0xc0000005",
            r"(?s)(the engine is up.*){3}",
            r"(?s)\[host\] hidden.*start anew.*\[host\] shown",
        ),
    ),
    "player-fault": Scenario(
        "a mistake in the media player: the page says so, and after a reload the film plays",
        site="app://local/demos/sample.mp4",
        seconds=24,
        environment={"PLAYER_FAULT_AT": "8"},
        taps=[(14, *RELOAD_BUTTON)],
        log_has=(
            r"the player has ended: fault 0xc0000005",
            r"(?s)(the player is up.*video h264 640 x 360.*){2}",
        ),
    ),
    "slow-unit": Scenario(
        "the unit takes 12 seconds for an answer: the program waits, notes it and goes on",
        site=SITE,
        seconds=40,
        environment={"UNIT": "slow"},
        log_has=(
            r"silent for 2 s: asking for the way to a server",
            r"the GUI thread is back after",
            r"\[net\] status 200",
        ),
    ),
    "no-network-rules": Scenario(
        "a unit whose firewall takes no rules: the program tells it instead of ending",
        site=SITE,
        seconds=20,
        environment={"UNIT": "no-rules"},
        log_has=(r"\[net\]",),
    ),
}


def run(name: str, scenario: Scenario) -> list[str]:
    """Runs one scenario and returns what went wrong."""
    folder = OUT / name
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    unit = Unit(folder)
    number, package = BROWSER, ROOT / "build/supernova.zip"
    if scenario.site:
        number = 0xE4
        package = make_site_package(folder, number, "99000228AA", scenario.site)
    unit.install(number, package)
    scenario.prepare(unit)

    end = scenario.seconds * SLOWER
    command = ["xvfb-run", "-a", "-s", "-screen 0 1024x1280x24", sys.executable]
    command += [ROOT / "tools/simulator/simulate.py", unit.app(number) / "app/web.exe"]
    command += ["--id", hex(number), "--root", unit.drives, "--cpu", CPU]
    command += ["--state", f"0.5,{scenario.opens_with}"]
    for second, state in scenario.states:
        command += ["--state", f"{second * SLOWER},{state}"]
    for second, x, y in scenario.taps:
        command += ["--tap", f"{second * SLOWER},{x},{y}"]
        command += ["--shot", f"{second * SLOWER - 0.5},{folder}/{second:g}s.png"]
    command += ["--shot", f"{end - 1},{folder}/end.png", "--close-at", str(end)]
    log_file = folder / "log.txt"
    with log_file.open("w") as log:
        result = subprocess.run(
            [str(part) for part in command],
            cwd=ROOT,
            env={**os.environ, **scenario.environment},
            stdout=log,
            stderr=subprocess.STDOUT,
            timeout=end * 4 + 60,
        )
    logs = [log_file, *sorted((unit.app(number) / "data").glob("*.log"))]
    unit.log = "\n".join(path.read_text(errors="replace") for path in logs)
    return problems(scenario, unit, result.returncode)


def problems(scenario: Scenario, unit: Unit, code: int) -> list[str]:
    found = []
    if code != scenario.ends_with:
        found.append(f"the simulator ended with {code}")
    if not re.search(r"\b0 problems", unit.log):
        found.append("the simulated unit has complaints")
    found += [
        f"the log says {line!r}" for line in re.findall(r".*(?:404 app:|\[js error).*", unit.log)
    ]
    found += [
        f"not in the log: {text}" for text in scenario.log_has if not re.search(text, unit.log)
    ]
    found += [f"in the log: {text}" for text in scenario.log_has_not if re.search(text, unit.log)]
    found += [f"missing: {file}" for file in scenario.files if not (unit.drives / file).exists()]
    found += [f"left behind: {file}" for file in scenario.no_files if (unit.drives / file).exists()]
    for file, text in scenario.texts.items():
        path = unit.drives / file
        has = path.read_text(errors="replace") if path.is_file() else "nothing"
        if text not in has:
            found.append(f"{file} has {has!r}, not {text!r}")
    if scenario.ends_with:
        return found  # it was gone before the last picture
    picture = unit.folder / "end.png"
    if not picture.is_file():
        found.append("no picture at the end")
    elif len(Image.open(picture).convert("RGB").getcolors(1 << 20) or range(100)) < 8:
        found.append("the last picture is empty")
    else:
        found += wrong_colors(picture, scenario.colors)
    return found


def wrong_colors(picture: Path, colors: dict[tuple[int, int], tuple[int, int, int]]) -> list[str]:
    """The screen has 65,536 colours, so each is a little off."""
    pixels = Image.open(picture).convert("RGB")
    seen = {place: pixels.getpixel(place) for place in colors}
    return [
        f"the last picture has {seen[place]} at {place}, not {color}"
        for place, color in colors.items()
        if max(abs(a - b) for a, b in zip(seen[place], color, strict=True)) > 8
    ]


def main() -> None:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("names", nargs="*", metavar="NAME", help=", ".join(SCENARIOS))
    names = parser.parse_args().names or list(SCENARIOS)
    if unknown := set(names) - set(SCENARIOS):
        parser.error(f"unknown: {', '.join(sorted(unknown))}")
    failed = False
    for name in names:
        found = run(name, SCENARIOS[name])
        print(f"{'FAILED' if found else 'ok':7}{name}: {SCENARIOS[name].what}", flush=True)
        for problem in found:
            print(f"       {problem}", flush=True)
        failed |= bool(found)
    sys.exit(failed)


if __name__ == "__main__":
    main()
