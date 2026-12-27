#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compare the same drag on two ARM builds. Pass the matching stage folder and set ELF if needed.

The measure covers touch, tick and drawing. It omits startup, inertia, Qt, display transfers and
video. The emulator clock is synthetic. Instructions per step cannot be converted into device FPS.
"""

import os
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

from bare_engine import HEIGHT, WIDTH, BareEngine

PAGE = """<!doctype html><meta charset=utf-8><style>
body { margin:0; color:#e9eef6; background:#101318 }
header,footer { height:54px; background:#263048; width:100% }
header { position:sticky; top:0; z-index:3 }
footer { position:fixed; bottom:0; z-index:4 }
section { padding:14px; height:62px; border-bottom:1px solid #394259 }
div { background:#e08952; height:8px; margin-top:8px; border-radius:4px }
</style><header>Readings</header>"""
ROWS = [
    f'<section>Channel {i}<div style="width:{10 + (i * 17) % 80}%"></div></section>'
    for i in range(64)
]


def measure(folder: Path) -> None:
    with TemporaryDirectory() as directory:
        stage = Path(directory)
        for path in folder.iterdir():
            if path.is_file():
                (stage / path.name).symlink_to(path.resolve())
        (stage / "web").mkdir()
        (stage / "web/scroll.html").write_text(PAGE + "".join(ROWS) + "<footer>Menu</footer>")
        os.environ["COUNT"] = "1"
        engine = BareEngine(stage)
        if not engine.call(engine.api["start"], WIDTH, HEIGHT, 0, 1):
            raise SystemExit("Engine did not start")
        engine.load("app://local/scroll.html")
        engine.run(400)
        engine.touch(1, 330, 660)
        engine.run(40)
        engine.pictures.clear()
        costs = []
        for step in range(1, 9):
            start = engine.instructions
            engine.touch(2, 330, 660 - step * 40)
            engine.run(40)
            costs.append(engine.instructions - start)
        if len(engine.pictures) != len(costs):
            raise SystemExit(f"Expected {len(costs)} pictures, got {len(engine.pictures)}")
        print(f"Instructions for each move: {costs}")
        print(f"Mean per move: {sum(costs) / len(costs):,.0f}")
        print(f"Peak host allocations: {engine.most_memory:,} bytes")


if __name__ == "__main__":
    measure(Path(sys.argv[1] if len(sys.argv) > 1 else "build/stage"))
