"""Checks the committed weather icon against the generator that produces it.

A generated asset that nobody regenerates goes stale silently, so this rebuilds it
into a temporary directory and compares. It also pins the two facts the widget code
relies on: the image format and its size.
"""

import pathlib
import re
import subprocess
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[3]
KIOSK = ROOT / "kiosk"
SCRIPT = KIOSK / "scripts" / "icon_from_svg.py"
SVG = KIOSK / "assets" / "weather.svg"
COMMITTED = KIOSK / "src" / "ui" / "assets"


class IconFromSvgTest(unittest.TestCase):
    def test_the_committed_asset_matches_the_svg(self):
        with tempfile.TemporaryDirectory() as tmp:
            out = pathlib.Path(tmp) / "weather"
            subprocess.run(
                [sys.executable, str(SCRIPT), "--svg", str(SVG), "--out", str(out), "--size", "40"],
                check=True,
                capture_output=True,
            )
            for suffix in (".h", ".cpp"):
                generated = out.with_suffix(suffix).read_text()
                committed = (COMMITTED / f"weather{suffix}").read_text()
                self.assertEqual(
                    generated,
                    committed,
                    f"weather{suffix} is out of date; rerun kiosk/scripts/icon_from_svg.py",
                )

    def test_the_descriptor_is_alpha_8bit_and_square(self):
        source = (COMMITTED / "weather.cpp").read_text()
        match = re.search(r"\{\s*(LV_IMG_CF_\w+),\s*0,\s*0,\s*(\d+),\s*(\d+)\s*\}", source)
        self.assertIsNotNone(match, "the descriptor is not in the expected shape")
        self.assertEqual(match.group(1), "LV_IMG_CF_ALPHA_8BIT")
        width, height = int(match.group(2)), int(match.group(3))
        self.assertEqual(width, height, "an icon cell is square")

        total = int(re.search(r"kWeatherAlpha\[(\d+)\]", source).group(1))
        self.assertEqual(total, width * height, "one byte per pixel")

    def test_the_alpha_has_transparent_corners_and_solid_strokes(self):
        source = (COMMITTED / "weather.cpp").read_text()
        start = source.index("{", source.index("kWeatherAlpha"))
        values = [int(v) for v in re.findall(r"\b(\d+)\b", source[start:].split("};")[0])]
        size = int(len(values) ** 0.5)
        self.assertEqual(size * size, len(values), "the alpha is a square")
        self.assertEqual(values[0], 0, "the top-left corner is outside the icon")
        self.assertEqual(values[-1], 0, "the bottom-right corner too")
        self.assertGreater(values.count(255), 0, "the stroke is solid somewhere")

    def test_the_source_svg_is_the_one_lucide_publishes(self):
        text = SVG.read_text()
        self.assertIn('viewBox="0 0 24 24"', text)
        self.assertIn('stroke-width="2"', text)
        paths = re.findall(r'<path[^>]*\sd="([^"]+)"', text)
        self.assertEqual(len(paths), 6, "cloud-sun is six paths")


if __name__ == "__main__":
    unittest.main()
