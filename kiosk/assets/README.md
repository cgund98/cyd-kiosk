# Assets

Source files for anything that ends up as a C array in `kiosk/src/ui/assets/`.
Nothing here is compiled; the generator writes the header and the source beside
the widgets that use them.

| File         | Generates                     | Command                              |
| ------------ | ----------------------------- | ------------------------------------ |
| `weather.svg`| `src/ui/assets/weather.h/.cpp` | `python3 scripts/icon_from_svg.py`    |

## weather.svg

Lucide's `cloud-sun`, from [lucide.dev](https://lucide.dev/icons/cloud-sun), under
the ISC licence. The icon is 24 by 24, drawn with strokes rather than fills, so the
generator rasterizes the stroke: it flattens every path and stamps a round brush
along it, which reproduces `stroke-linecap="round"` and `stroke-linejoin="round"`
without a stroker library.

Only the geometry is kept in the header. The colour comes from the widget, through
LVGL's image recolor, so the same asset draws in the accent colour on the grid and
could draw in another colour elsewhere.
