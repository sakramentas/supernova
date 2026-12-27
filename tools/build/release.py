#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Collects what a GitHub release needs: the package that cars get, and the notes.

    release.py VERSION FOLDER

FOLDER gets the package and notes.md: the text of docs/releases/VERSION.md, the version's part of
the changelog, and the package's sum. Stops if anything does not fit together, so that a release
never shows something else than what the store offers.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import sys
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def stop(reason: str) -> None:
    sys.exit(f"release.py: {reason}")


def version_of_source() -> str:
    header = (ROOT / "src/host/version.h").read_text()
    return re.search(r'SUPERNOVA_VERSION "([^"]+)"', header)[1]


def entry_in_store(version: str) -> dict:
    app = json.loads((ROOT / "spappstore.json").read_text())["apps"][0]
    if app["version"] != version:
        stop(f"the store offers {app['version']}, not {version}: publish the package first")
    return app


def download_package(entry: dict, folder: Path) -> None:
    with urllib.request.urlopen(entry["url"]) as answer:
        package = answer.read()
    if hashlib.sha256(package).hexdigest() != entry["sha256"]:
        stop(f"{entry['url']} is not the file whose sum is in spappstore.json")
    (folder / entry["url"].rsplit("/", 1)[1]).write_bytes(package)


def part_of_changelog(version: str) -> str:
    changelog = (ROOT / "CHANGELOG.md").read_text()
    part = re.search(
        rf"^## \[{re.escape(version)}\][^\n]*\n(.*?)(?=^## |^\[[^\]]+\]: |\Z)",
        changelog,
        re.MULTILINE | re.DOTALL,
    )
    if not part:
        stop(f"CHANGELOG.md has no part for {version}")
    return part[1].strip()


def write_notes(version: str, sha256: str) -> str:
    highlights = ROOT / f"docs/releases/{version}.md"
    if not highlights.exists():
        stop(f"docs/releases/{version}.md is missing")
    return "\n\n".join(
        [
            highlights.read_text().strip(),
            "## Changelog",
            part_of_changelog(version),
            f"---\n\nThe package is the one that Homebrew downloads. SHA-256: `{sha256}`\n",
        ]
    )


def main() -> None:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("version", help="such as 0.7.0")
    parser.add_argument("folder", type=Path)
    arguments = parser.parse_args()

    version = arguments.version
    if version_of_source() != version:
        stop(f"the source is {version_of_source()} by now, not {version}")
    entry = entry_in_store(version)
    notes = write_notes(version, entry["sha256"])
    arguments.folder.mkdir(parents=True, exist_ok=True)
    download_package(entry, arguments.folder)
    (arguments.folder / "notes.md").write_text(notes)
    print(f"{arguments.folder}: Supernova {version}, {entry['size']} bytes, and its notes")


if __name__ == "__main__":
    main()
