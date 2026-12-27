#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Collects what a GitHub release needs: the package that cars get, and the notes.

    release.py VERSION FOLDER

FOLDER gets the package, notes.md and commit.txt. The notes are the text of docs/releases/VERSION.md,
the version's part of the changelog, and the package's sum. The commit is the one that offered the
version to cars: that is where the tag belongs, even if main has moved on. Stops if anything does
not fit together, so that a release never shows something else than what the store offers.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import subprocess
import sys
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def stop(reason: str) -> None:
    sys.exit(f"release.py: {reason}")


def git(*arguments: str) -> str:
    return subprocess.run(
        ["git", *arguments], cwd=ROOT, check=True, capture_output=True, text=True
    ).stdout


def entry_in_store(version: str) -> dict:
    """What the store offers now, or as an older version to go back to."""
    app = json.loads((ROOT / "spappstore.json").read_text())["apps"][0]
    for entry in (app, *app.get("versions", [])):
        if entry["version"] == version:
            return entry
    stop(f"the store does not offer {version}: publish the package first")


def commit_that_published(version: str, entry: dict) -> str:
    """The first commit of the main line with this package in spappstore.json."""
    package = entry["url"].rsplit("/", 1)[1]
    history = ["log", "--first-parent", "--diff-merges=first-parent", "--reverse", "--format=%H"]
    commits = git(*history, f"-S{package}", "--", "spappstore.json").split()
    if not commits:
        stop(f"no commit offers {package}")
    header = git("show", f"{commits[0]}:src/host/version.h")
    source = re.search(r'SUPERNOVA_VERSION "([^"]+)"', header)[1]
    if source != version:
        stop(f"the source of {commits[0][:9]}, which offers {version}, is {source}")
    return commits[0]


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
    entry = entry_in_store(version)
    commit = commit_that_published(version, entry)
    notes = write_notes(version, entry["sha256"])
    arguments.folder.mkdir(parents=True, exist_ok=True)
    download_package(entry, arguments.folder)
    (arguments.folder / "notes.md").write_text(notes)
    (arguments.folder / "commit.txt").write_text(commit)
    print(f"{arguments.folder}: Supernova {version}, {entry['size']} bytes, for {commit[:9]}")


if __name__ == "__main__":
    main()
