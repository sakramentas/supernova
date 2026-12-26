#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Finds links in the documentation that lead nowhere, and paths that do not exist any more.

    check-docs.py

Looks at every Markdown file: relative links with their headings, and words in backticks that look
like a file of ours, such as `src/host/version.h`.
"""

from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
LINK = re.compile(r"\]\(([^)\s]+)\)")
CODE_BLOCK = re.compile(r"^```.*?^```", re.MULTILINE | re.DOTALL)
OUR_PATH = re.compile(r"`((?:src|tools|tests|mk|assets|docs|third_party)/[\w./-]+)`")


def heading_anchors(text: str) -> set[str]:
    anchors = set()
    for heading in re.findall(r"^#+ (.+)$", CODE_BLOCK.sub("", text), re.MULTILINE):
        plain = re.sub(r"[`*]|\[([^\]]*)\]\([^)]*\)", r"\1", heading).lower()
        anchors.add(re.sub(r"[^\w\- ]", "", plain).replace(" ", "-"))
    return anchors


def problems_in(path: Path) -> list[str]:
    text = CODE_BLOCK.sub("", path.read_text())
    problems = []
    for link in LINK.findall(text):
        if re.match(r"[a-z]+:", link):
            continue
        target, _, anchor = link.partition("#")
        file = (path.parent / target).resolve() if target else path
        if not file.exists():
            problems.append(f"the link {link} leads nowhere")
        elif anchor and file.suffix == ".md" and anchor not in heading_anchors(file.read_text()):
            problems.append(f"{target or 'this page'} has no heading #{anchor}")
    problems += [
        f"{name} does not exist" for name in OUR_PATH.findall(text) if not (ROOT / name).exists()
    ]
    return problems


def main() -> None:
    listing = subprocess.run(
        ["git", "ls-files", "*.md"], cwd=ROOT, capture_output=True, text=True, check=True
    )
    found = False
    for name in listing.stdout.split():
        for problem in problems_in(ROOT / name):
            print(f"{name}: {problem}")
            found = True
    sys.exit(found)


if __name__ == "__main__":
    main()
