#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Writes assets/brand/wordmark.svg: SUPERNOVA BROWSER as outlines, the same everywhere.

    make-wordmark.py

Needs fonttools. The result is committed, so only those who change the brand have to run this.
"""

from __future__ import annotations

from pathlib import Path

from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.transformPen import TransformPen
from fontTools.ttLib import TTFont

ROOT = Path(__file__).resolve().parents[2]
FONTS = ROOT / "assets/fonts"
WIDTH = 700


def outline(text: str, font_file: str, size: float, spacing: float, baseline: float) -> str:
    """The text as the d attribute of an SVG path, centred in WIDTH."""
    font = TTFont(FONTS / font_file)
    glyphs, names, advances = font.getGlyphSet(), font.getBestCmap(), font["hmtx"]
    scale = size / font["head"].unitsPerEm
    width = sum(advances[names[ord(c)]][0] * scale + spacing for c in text) - spacing
    x = (WIDTH - width) / 2
    pen = SVGPathPen(glyphs, ntos=lambda value: f"{value:.1f}".rstrip("0").rstrip("."))
    for character in text:
        name = names[ord(character)]
        glyphs[name].draw(TransformPen(pen, (scale, 0, 0, -scale, x, baseline)))
        x += advances[name][0] * scale + spacing
    return pen.getCommands()


def main() -> None:
    name = outline("SUPERNOVA", "font-semibold.ttf", 86, 14, 66)
    kind = outline("BROWSER", "font-regular.ttf", 32, 17, 122)
    (ROOT / "assets/brand/wordmark.svg").write_text(
        f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {WIDTH} 128" '
        f'width="{WIDTH}" height="128" role="img" aria-label="Supernova Browser">\n'
        f'  <path fill="#FFFFFF" d="{name}"/>\n'
        f'  <path fill="#A5A1AF" d="{kind}"/>\n'
        "</svg>\n"
    )


if __name__ == "__main__":
    main()
