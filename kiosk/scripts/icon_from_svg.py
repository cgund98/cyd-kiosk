#!/usr/bin/env python3
"""Rasterizes a stroke-only SVG into an LVGL 8 alpha-8bit image.

Only the subset of SVG this project uses is implemented: absolute and relative
path commands, round caps and joins, one stroke width, no fills, no transforms.
That is enough for a Lucide icon and no more, which is why there is a script here
rather than a conversion tool in the build.

Run it from anywhere; it writes kiosk/src/ui/assets/weather.h and .cpp beside the
files that include them.
"""

from __future__ import annotations

import argparse
import math
import pathlib
import re
import sys

NUMBER = re.compile(r"[-+]?(?:\d*\.\d+|\d+\.?)(?:[eE][-+]?\d+)?")

# How many samples each curve is flattened into. The brush hides the seams, so
# this only has to be fine enough that no sample is more than a pixel apart.
CURVE_STEPS = 24


class Path:
    """The points of one path's stroke centerline, in viewBox units."""

    def __init__(self) -> None:
        self.polylines: list[list[tuple[float, float]]] = []

    def start(self, x: float, y: float) -> None:
        self.polylines.append([(x, y)])

    def line(self, x: float, y: float) -> None:
        self.polylines[-1].append((x, y))

    def curve(self, points: list[tuple[float, float]]) -> None:
        self.polylines[-1].extend(points[1:])


def cubic(p0, p1, p2, p3, steps=CURVE_STEPS):
    out = []
    for i in range(1, steps + 1):
        t = i / steps
        u = 1 - t
        x = u * u * u * p0[0] + 3 * u * u * t * p1[0] + 3 * u * t * t * p2[0] + t * t * t * p3[0]
        y = u * u * u * p0[1] + 3 * u * u * t * p1[1] + 3 * u * t * t * p2[1] + t * t * t * p3[1]
        out.append((x, y))
    return out


def arc(start, rx, ry, rotation, large, sweep, end, steps=CURVE_STEPS * 2):
    """SVG elliptical arc, endpoint to center parameterization (SVG 1.1 F.6)."""
    x1, y1 = start
    x2, y2 = end
    if (x1, y1) == (x2, y2):
        return []
    rx, ry = abs(rx), abs(ry)
    if rx == 0 or ry == 0:
        return [end]

    phi = math.radians(rotation)
    cos_phi, sin_phi = math.cos(phi), math.sin(phi)
    dx2, dy2 = (x1 - x2) / 2, (y1 - y2) / 2
    x1p = cos_phi * dx2 + sin_phi * dy2
    y1p = -sin_phi * dx2 + cos_phi * dy2

    # Scale the radii up if they are too small to reach the end point.
    lam = (x1p * x1p) / (rx * rx) + (y1p * y1p) / (ry * ry)
    if lam > 1:
        rx *= math.sqrt(lam)
        ry *= math.sqrt(lam)

    num = rx * rx * ry * ry - rx * rx * y1p * y1p - ry * ry * x1p * x1p
    den = rx * rx * y1p * y1p + ry * ry * x1p * x1p
    factor = math.sqrt(max(0.0, num / den)) if den else 0.0
    if large == sweep:
        factor = -factor
    cxp = factor * rx * y1p / ry
    cyp = -factor * ry * x1p / rx

    cx = cos_phi * cxp - sin_phi * cyp + (x1 + x2) / 2
    cy = sin_phi * cxp + cos_phi * cyp + (y1 + y2) / 2

    def angle(ux, uy, vx, vy):
        dot = ux * vx + uy * vy
        norm = math.hypot(ux, uy) * math.hypot(vx, vy)
        a = math.acos(max(-1.0, min(1.0, dot / norm))) if norm else 0.0
        return -a if ux * vy - uy * vx < 0 else a

    theta1 = angle(1, 0, (x1p - cxp) / rx, (y1p - cyp) / ry)
    delta = angle((x1p - cxp) / rx, (y1p - cyp) / ry, (-x1p - cxp) / rx, (-y1p - cyp) / ry)
    if not sweep and delta > 0:
        delta -= 2 * math.pi
    elif sweep and delta < 0:
        delta += 2 * math.pi

    out = []
    for i in range(1, steps + 1):
        theta = theta1 + delta * i / steps
        px = rx * math.cos(theta)
        py = ry * math.sin(theta)
        out.append((cos_phi * px - sin_phi * py + cx, sin_phi * px + cos_phi * py + cy))
    return out


TOKEN = re.compile(r"[MmLlHhVvCcSsQqTtAaZz]|[-+]?(?:\d*\.\d+|\d+\.?)(?:[eE][-+]?\d+)?")

# How many numbers each command consumes. Z takes none.
ARITY = {"M": 2, "L": 2, "H": 1, "V": 1, "C": 6, "S": 4, "Q": 4, "T": 2, "A": 7, "Z": 0}


def parse_path(d: str) -> Path:
    """Flattens one path's `d` attribute into polylines."""
    path = Path()
    tokens = TOKEN.findall(d)
    index = 0
    command = None
    x = y = 0.0
    start_point = (0.0, 0.0)
    last_control = None
    # After a moveto, further coordinate pairs are linetos. Every other command
    # repeats as itself.
    repeat_as = {"M": "L", "m": "l"}

    while index < len(tokens):
        token = tokens[index]
        if token.isalpha():
            command = token
            index += 1
            if command in "Zz":
                path.line(*start_point)
                x, y = start_point
                last_control = None
            continue

        if command is None:
            raise SystemExit(f"a number with no command: {token}")

        kind = command.upper()
        count = ARITY[kind]
        values = [float(v) for v in tokens[index : index + count]]
        if len(values) != count:
            raise SystemExit(f"{command} needs {count} numbers, found {len(values)}")
        index += count

        relative = command.islower()
        if kind == "M":
            nx, ny = values
            if relative:
                nx, ny = x + nx, y + ny
            x, y = nx, ny
            start_point = (x, y)
            path.start(x, y)
            last_control = None
        elif kind == "L":
            nx, ny = values
            if relative:
                nx, ny = x + nx, y + ny
            x, y = nx, ny
            path.line(x, y)
            last_control = None
        elif kind == "H":
            x = x + values[0] if relative else values[0]
            path.line(x, y)
            last_control = None
        elif kind == "V":
            y = y + values[0] if relative else values[0]
            path.line(x, y)
            last_control = None
        elif kind == "C":
            if relative:
                values = [values[i] + (x if i % 2 == 0 else y) for i in range(6)]
            c1 = (values[0], values[1])
            c2 = (values[2], values[3])
            end = (values[4], values[5])
            path.curve(cubic((x, y), c1, c2, end))
            x, y = end
            last_control = c2
        elif kind in "SQ":
            # A quadratic, raised to a cubic so there is one flattener. S reflects
            # the previous control point, Q carries its own.
            if kind == "S":
                if relative:
                    values = [values[i] + (x if i % 2 == 0 else y) for i in range(4)]
                control = ((2 * x - last_control[0], 2 * y - last_control[1])
                           if last_control else (x, y))
                end = (values[2], values[3])
            else:
                if relative:
                    values = [values[i] + (x if i % 2 == 0 else y) for i in range(4)]
                control = (values[0], values[1])
                end = (values[2], values[3])
            c1 = (x + 2 / 3 * (control[0] - x), y + 2 / 3 * (control[1] - y))
            c2 = (end[0] + 2 / 3 * (control[0] - end[0]), end[1] + 2 / 3 * (control[1] - end[1]))
            path.curve(cubic((x, y), c1, c2, end))
            x, y = end
            last_control = control
        elif kind == "T":
            if relative:
                values = [values[i] + (x if i % 2 == 0 else y) for i in range(2)]
            control = ((2 * x - last_control[0], 2 * y - last_control[1])
                       if last_control else (x, y))
            end = (values[0], values[1])
            c1 = (x + 2 / 3 * (control[0] - x), y + 2 / 3 * (control[1] - y))
            c2 = (end[0] + 2 / 3 * (control[0] - end[0]), end[1] + 2 / 3 * (control[1] - end[1]))
            path.curve(cubic((x, y), c1, c2, end))
            x, y = end
            last_control = control
        elif kind == "A":
            rx, ry, rotation, large, sweep = values[0:5]
            end = (values[5], values[6])
            if relative:
                end = (x + end[0], y + end[1])
            path.curve(arc((x, y), rx, ry, rotation, large != 0, sweep != 0, end))
            x, y = end
            last_control = None
        else:  # pragma: no cover - ARITY and this branch cover every letter
            raise AssertionError(kind)

        command = repeat_as.get(command, command)

    return path


def rasterize(polylines, view: float, size: int, stroke: float, supersample: int) -> list[int]:
    """Stamps a round brush along every polyline, then box-filters to size."""
    scale = size * supersample / view
    side = size * supersample
    canvas = bytearray(side * side)
    radius = stroke / 2 * scale

    # A disc of offsets, computed once. Everything inside it is brush.
    reach = int(math.ceil(radius))
    disc = []
    for dy in range(-reach, reach + 1):
        for dx in range(-reach, reach + 1):
            if dx * dx + dy * dy <= radius * radius:
                disc.append((dx, dy))

    for points in polylines:
        for i in range(len(points) - 1):
            (x0, y0), (x1, y1) = points[i], points[i + 1]
            length = math.hypot(x1 - x0, y1 - y0) * scale
            steps = max(1, int(math.ceil(length)))
            for step in range(steps + 1):
                t = step / steps
                px = int((x0 + (x1 - x0) * t) * scale)
                py = int((y0 + (y1 - y0) * t) * scale)
                for dx, dy in disc:
                    x, y = px + dx, py + dy
                    if 0 <= x < side and 0 <= y < side:
                        canvas[y * side + x] = 1
        # A path of one point still needs a dot: the brush is the cap.
        if len(points) == 1:
            px, py = int(points[0][0] * scale), int(points[0][1] * scale)
            for dx, dy in disc:
                x, y = px + dx, py + dy
                if 0 <= x < side and 0 <= y < side:
                    canvas[y * side + x] = 1

    alpha = [0] * (size * size)
    per_pixel = supersample * supersample
    for y in range(size):
        for x in range(size):
            total = 0
            for sy in range(supersample):
                row = (y * supersample + sy) * side + x * supersample
                total += sum(canvas[row : row + supersample])
            alpha[y * size + x] = round(255 * total / per_pixel)
    return alpha


def read_svg(path: pathlib.Path) -> tuple[float, float, float, list[str]]:
    text = path.read_text()
    view = re.search(r'viewBox="([^"]+)"', text)
    if view is None:
        raise SystemExit("the SVG has no viewBox")
    parts = [float(p) for p in re.split(r"[ ,]+", view.group(1)) if p]
    width = parts[2]
    stroke = re.search(r'stroke-width="([\d.]+)"', text)
    stroke_width = float(stroke.group(1)) if stroke else 1.0
    paths = re.findall(r'<path[^>]*\sd="([^"]+)"', text)
    if not paths:
        # A single line with the attribute order reversed is not worth supporting.
        raise SystemExit("no <path d=\"...\"> elements found")
    return width, parts[3] if len(parts) > 3 else width, stroke_width, paths


def emit(alpha: list[int], size: int, out: pathlib.Path, source: str) -> None:
    header = out.with_suffix(".h")
    source_file = out.with_suffix(".cpp")

    header.write_text(
        f"""#pragma once

#include <lvgl.h>

namespace ui {{
namespace assets {{

// {source}, {size}x{size}, 8-bit alpha. Generated by
// kiosk/scripts/icon_from_svg.py; edit the SVG, not this file. The colour comes
// from the widget through LVGL's image recolor, so the same bytes draw in any
// palette entry.
extern const lv_img_dsc_t weather;

}}  // namespace assets
}}  // namespace ui
"""
    )

    lines = []
    for y in range(size):
        row = alpha[y * size : (y + 1) * size]
        lines.append("    " + ", ".join(f"{v:3d}" for v in row) + ",")
    body = "\n".join(lines)

    source_file.write_text(
        f"""#include "ui/assets/weather.h"

namespace ui {{
namespace assets {{
namespace {{

// One byte per pixel. 0 is transparent and 255 is solid, so the panel blends the
// edge pixels against whatever is behind them.
const uint8_t kWeatherAlpha[{size * size}] = {{
{body}
}};

}}  // namespace

const lv_img_dsc_t weather = {{
    {{LV_IMG_CF_ALPHA_8BIT, 0, 0, {size}, {size}}},
    sizeof(kWeatherAlpha),
    kWeatherAlpha,
}};

}}  // namespace assets
}}  // namespace ui
"""
    )


def preview(alpha: list[int], size: int) -> str:
    ramp = " .:-=+*#%@"
    out = []
    for y in range(size):
        row = alpha[y * size : (y + 1) * size]
        out.append("".join(ramp[min(len(ramp) - 1, v * len(ramp) // 256)] for v in row))
    return "\n".join(out)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    # Both defaults are relative to this kiosk directory, not the shell's cwd, so
    # the script behaves the same from the repository root and from kiosk/.
    kiosk = pathlib.Path(__file__).resolve().parents[1]
    parser.add_argument("--svg", default=str(kiosk / "assets" / "weather.svg"))
    parser.add_argument("--out", default=str(kiosk / "src" / "ui" / "assets" / "weather"))
    parser.add_argument("--size", type=int, default=40)
    parser.add_argument("--supersample", type=int, default=8)
    parser.add_argument("--preview", action="store_true", help="print the bitmap as text")
    args = parser.parse_args()

    svg = pathlib.Path(args.svg)
    width, height, stroke, paths = read_svg(svg)
    if width != height:
        print("the icon must be square", file=sys.stderr)
        return 1

    polylines = []
    for d in paths:
        polylines.extend(parse_path(d).polylines)

    alpha = rasterize(polylines, width, args.size, stroke, args.supersample)
    out = pathlib.Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    emit(alpha, args.size, out, svg.name)

    if args.preview:
        print(preview(alpha, args.size))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
