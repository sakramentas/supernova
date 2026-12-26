#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Puts several screenshots next to each other into one picture, for a quick look at all of them."""

import argparse
from pathlib import Path

from PIL import Image

# Half the size of the unit's screen, and a grey line between the pictures.
WIDTH, HEIGHT = 374, 428
GAP = 8
COLUMNS = 4
BACKGROUND = "#808080"


def montage(paths: list[Path]) -> Image.Image:
    columns = min(COLUMNS, len(paths))
    rows = -(-len(paths) // columns)  # rounded up
    result = Image.new("RGB", (columns * (WIDTH + GAP), rows * (HEIGHT + GAP)), BACKGROUND)
    for i, path in enumerate(paths):
        with Image.open(path) as picture:
            small = picture.convert("RGB")
        small.thumbnail((WIDTH, HEIGHT), Image.Resampling.LANCZOS)  # an open tile is less high
        row, column = divmod(i, columns)
        result.paste(small, (column * (WIDTH + GAP), row * (HEIGHT + GAP)))
    return result


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="the picture to write")
    parser.add_argument(
        "pictures", type=Path, nargs="+", help="the screenshots, from left to right"
    )
    arguments = parser.parse_args()
    montage(arguments.pictures).save(arguments.output)


if __name__ == "__main__":
    main()
