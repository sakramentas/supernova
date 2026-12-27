#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Builds the installable package for the head unit.

    package.py OUT.zip                                          the browser
    package.py OUT.zip --site https://packagist.org/ \\
        --name Packagist --id 0xE4 --part 99000228AA            one site as an app of its own

A site app made here is the same thing that the browser makes by itself in the car (see
src/host): the same program with a site.txt, a name and icons of its own.

`make package` calls it. By hand it needs `make device stage` first.
"""

from __future__ import annotations

import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[2]
SENSUS_APPS = Path(os.environ.get("SENSUS_APPS", ROOT / "deps/ayastrebov/sensus-apps/source"))

# The browser keeps the identity that it had before it was called Supernova, so that the unit
# treats a new version as an update and keeps the data.
BROWSER_ID = "0xE3"
BROWSER_PART = "99000227AA"
BROWSER_NAME = "Supernova"

# File name and size of every icon that the manifest names.
ICONS = {"app_pane.png": 84, "icon.png": 84, "mini.png": 80, "tile.png": 176}

# The tile in an icon of that size. The menu of the head unit writes the app's name so close to the
# icon that a tile without a margin covers it. src/engine/site_app_icons.cpp has the same sizes.
TILE_SIZES = {84: 62, 80: 60, 176: 126}

# The pages that a site app needs. The browser gets all of them.
SITE_APP_PAGES = ("media.html", "media.js", "streaming.html", "shared/supernova.css")

# AudioPriority 0 is that of a music player: the unit gives its sound only to such an app. The same
# goes for the apps of sites, which get a copy of this manifest.
# IHU: where the store offers the package. It has run in a car with 3.2 only, but is built for the
# older processor of the 3.0 as well.
MANIFEST = """\
PackageID = {id}
PartNumber = {part}
ApplicationName = {name}
Category = 3
ViewProcess = web.exe
Version = {code}
VersionName = {version}
MemoryKB = 20480
AudioPriority = 0
Author = Supernova contributors
Summary = {summary}
IHU = 3.0 3.1 3.2
"""


def read_version() -> tuple[str, int]:
    """The version and its number in the unit's eyes, from src/host/version.h."""
    text = (ROOT / "src/host/version.h").read_text()
    name = re.search(r'#define SUPERNOVA_VERSION "([^"]+)"', text)
    code = re.search(r"#define SUPERNOVA_VERSION_CODE (\d+)", text)
    if not name or not code:
        sys.exit("src/host/version.h does not name a version")
    return name[1], int(code[1])


def letter_icon(size: int, letter: str, colour: str) -> Image.Image:
    """A tile with round corners and one letter, for sites without a picture."""
    scale = 4
    side = size * scale
    image = Image.new("RGBA", (side, side))
    draw = ImageDraw.Draw(image)
    tile = TILE_SIZES[size] * scale
    margin = (side - tile) // 2
    draw.rounded_rectangle((margin, margin, side - margin, side - margin), tile // 4, fill=colour)
    font = ImageFont.truetype(str(ROOT / "assets/fonts/font-semibold.ttf"), int(tile * 0.6))
    draw.text((side / 2, side / 2), letter, "white", font, "mm")
    return image.resize((size, size), Image.Resampling.LANCZOS)


def write_icons(folder: Path, name: str, colour: str, is_browser: bool) -> None:
    for file, size in ICONS.items():
        brand = ROOT / f"assets/brand/icons/icon-{size}.png"
        if is_browser and brand.is_file():
            shutil.copy(brand, folder / file)
        else:
            letter_icon(size, name[0].upper(), f"#{colour}").save(folder / file)


def fill_package(folder: Path, args: argparse.Namespace) -> None:
    """Puts everything but the manifest into the folder."""
    (folder / "qml").mkdir()
    shutil.copy(ROOT / "src/host/main.qml", folder / "qml")
    for file in ("build/device/web.exe", "build/runtime.bin", "build/entities.bin"):
        shutil.copy(ROOT / file, folder)
    for font in (ROOT / "assets/fonts").glob("*.ttf"):
        shutil.copy(font, folder)
    shutil.copy(ROOT / "third_party/LICENSES.txt", folder)
    (folder / "name.txt").write_text(args.name, encoding="utf-8")

    pages = ROOT / "build/stage/web"
    if args.site and not args.site.startswith("app:"):
        (folder / "site.txt").write_text(args.site)
        (folder / "web").mkdir()
        for page in SITE_APP_PAGES:
            (folder / "web" / page).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy(pages / page, folder / "web" / page)
    else:
        if args.site:
            (folder / "site.txt").write_text(args.site)
        # bad.html misbehaves on purpose. It is for the simulator, not for a car.
        skip = None if args.site else shutil.ignore_patterns("bad.html")
        shutil.copytree(pages, folder / "web", ignore=skip)


def write_manifest(folder: Path, args: argparse.Namespace) -> None:
    summary = f"{args.site} as an app" if args.site else "A web browser for the head unit"
    with tempfile.TemporaryDirectory() as temp:
        conf = Path(temp) / "app.conf"
        conf.write_text(
            MANIFEST.format(
                id=args.id,
                part=args.part,
                name=args.name,
                code=args.version_code,
                version=args.version,
                summary=f"{summary}. Experimental. Use it only while parked.",
            ),
            encoding="utf-8",
        )
        subprocess.run([sys.executable, SENSUS_APPS / "tools/ihu-manifest.py", conf, folder], check=True)


def main() -> None:
    version, version_code = read_version()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("out", type=Path)
    parser.add_argument("--id", default=BROWSER_ID, help="PackageID, 0x50 to 0xFF")
    parser.add_argument("--part", default=BROWSER_PART, help="part number, 8 digits and 2 letters")
    parser.add_argument("--name", default=BROWSER_NAME, help="as shown on the home screen")
    parser.add_argument("--site", default="", help="makes an app of this address")
    parser.add_argument("--colour", default="7738ed", help="of a letter icon, as RRGGBB")
    parser.add_argument("--version", default=version)
    parser.add_argument("--version-code", type=int, default=version_code)
    args = parser.parse_args()
    if args.site and not args.site.startswith(("https://", "app://")):
        parser.error("the head unit lets only https:// out")

    with tempfile.TemporaryDirectory() as temp:
        folder = Path(temp) / "package"
        folder.mkdir()
        fill_package(folder, args)
        write_icons(folder, args.name, args.colour, is_browser=not args.site)
        write_manifest(folder, args)
        args.out.parent.mkdir(parents=True, exist_ok=True)
        with zipfile.ZipFile(args.out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as package:
            for file in sorted(folder.rglob("*")):
                if file.is_file():
                    package.write(file, file.relative_to(folder))
    print(f"{args.out}: {args.name} {args.version} ({args.version_code}), {args.out.stat().st_size} bytes")


if __name__ == "__main__":
    main()
