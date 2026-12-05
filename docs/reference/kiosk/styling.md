# Kiosk styling

The palette, sizes, spacing and widgets the kiosk draws with, and the rules a new
utility view follows. What each screen holds is [Kiosk UI](ui.md).

## Palette

Fixed, in `ui/theme.h`, in RGB565. There is no user accent setting and no per-utility
colour.

| Name         | Value     | Used for                                          |
| ------------ | --------- | ------------------------------------------------- |
| `background()` | `#101216` | The panel behind everything, and pressed grid cells |
| `panel()`    | `#1c2028` | Grid cells, the title bar, the overlay, the toggle button |
| `text()`     | `#f2f4f8` | Values, titles, body copy                         |
| `muted()`    | `#8a92a2` | Labels, hints, the status paragraph               |
| `warning()`  | `#ffb02e` | Status headings, the stale marker, any note that something is wrong |
| `accent()`   | `#4cc2ff` | Icons, the condition line, the back arrow, the busy marker |

Three rules keep the palette doing its job:

1. **Take a colour from `theme::`, never write one in a widget file.** A new literal
   is a new colour nobody chose.
2. **`warning()` only ever means "not current".** It is not emphasis.
3. **`accent()` marks what is interactive or live.** An icon that opens something, a
   control, a back arrow.

Colour is set per widget with `lv_obj_set_style_*_color(obj, theme::..., 0)`, for
state 0. Nothing themes itself and no widget inherits a colour it was not given.

## Sizes

The 2.8" CYD panel is 320 by 240, landscape. `theme::kScreenWidth` and
`kScreenHeight` hold it; `board_pins.h` has the same pair for the board layer, and
`ui/` keeps its own copy so a widget file does not include a board header.

| Constant              | Value | Where                        |
| --------------------- | ----- | ---------------------------- |
| `kScreenWidth`        | 320   | `ui/theme.h`                 |
| `kScreenHeight`       | 240   | `ui/theme.h`                 |
| `kTileGap`            | 4     | `ui/theme.h`                 |
| `kTilePadding`        | 6     | `ui/theme.h`                 |
| `kTopBarHeight`       | 40    | `ui/theme.h`                 |
| Grid columns          | 2     | `ui/grid.cpp`                |
| Grid gap              | 8     | `ui/grid.cpp`                |
| Grid cell             | 148 by 68 | `ui/grid.cpp`            |
| Weather icon          | 40 by 40 | the asset in `ui/assets/` |
| Back button           | 56 by 34 | `ui/utility_view.cpp`    |
| Overlay               | 280 by 180 | `ui/screen.cpp`        |
| Toggle button         | 260 by 56 | `ui/views/homeassistant_view.cpp` |

Cells size from the panel rather than from a literal: the grid divides the width by
its column count and subtracts the gaps. Adding a column changes every cell.

## Fonts

Two, both Montserrat, both compiled in. A third size costs flash and means editing
`include/lv_conf.h`; nothing else picks it up.

| Font                     | Used for                                     |
| ------------------------ | -------------------------------------------- |
| `lv_font_montserrat_24`  | A value, a screen heading, a utility title   |
| `lv_font_montserrat_14`  | Everything else: labels, notes, the body     |

`lv_font_montserrat_14` is the default, so a label that needs the small size can
leave it unset.

## Spacing

- A gap around and between grid cells, `kTileGap` in a tile and 8 in the grid.
- `kTilePadding` inside a panel: a grid cell, the overlay, a utility view's body.
- A utility body adds 4 to `kTilePadding`, because the title bar already separates it
  from the screen edge.
- Positions inside a body are explicit `LV_ALIGN_TOP_LEFT` offsets, in pixels, from
  the body's top-left. The bodies are laid out at build time and do not reflow.

## Widgets

Only four are compiled in. Turning another on adds code to every build and to the
flash budget, so a new widget is a deliberate change to `include/lv_conf.h`.

| Widget        | Helpers                                   | Roles                                        |
| ------------- | ----------------------------------------- | -------------------------------------------- |
| `lv_obj_t`    | `lv_obj_create`                           | Screens, pages, cells, the title bar, the body holder |
| `lv_label_t`  | `lv_label_create`                         | Every piece of text on the panel              |
| `lv_btn_t`    | `lv_btn_create`                           | Back button, overlay Close, Home Assistant toggle |
| `lv_img_t`    | `lv_img_create`                           | A utility's own icon artwork                  |

Everything else is off: no list, no chart, no switch, no textarea, no menu. A
calendar view would need a list or a series of labels; that choice comes with the
view, not with this page.

### Constructing one

There is no shared widget factory. Each file has a two-line helper for the shape it
repeats, and a container is stripped of LVGL's default styling before it is dressed:

```cpp
lv_obj_t* box = lv_obj_create(parent);
lv_obj_set_size(box, width, height);
lv_obj_set_style_bg_color(box, theme::panel(), 0);
lv_obj_set_style_radius(box, 6, 0);
lv_obj_set_style_border_width(box, 0, 0);
lv_obj_set_style_pad_all(box, theme::kTilePadding, 0);
```

`lv_obj_remove_style_all` is used where a widget must not draw LVGL's own
background: the grid page, the status screen, and a utility view's root, title bar
and body.

### Style rules

1. **No default LVGL theme in the finished product.** Buttons get
   `lv_obj_set_style_shadow_width(btn, 0, 0)` and an explicit background, because the
   default theme's shadow and gradient read as a phone UI, not a kiosk.
2. **A tap target is at least 34 pixels high.** The back button is 34, the toggle 56.
   A finger on a 2.8" resistive panel misses anything smaller.
3. **Text is a label with an explicit colour.** Never rely on the inherited colour;
   `muted()` and `text()` carry meaning.
4. **A press must be visible.** `LV_STATE_PRESSED` is set on grid cells, in the
   background colour, so a tap shows before the view opens.
5. **Nothing animates.** No `lv_anim`, no transitions. A redraw is a new value.
6. **Do not restyle a widget on every frame.** Setting a label's text invalidates it,
   so the code compares before writing, and the grid and utility view repaint only
   the entries whose revision moved.

## Icons

Two kinds, both in `ui/icons.h`:

- A **font glyph** from LVGL's symbol range, for a utility whose shape is obvious.
  It costs no flash and no asset.
- **Generated artwork** for a utility whose shape carries meaning. Weather is Lucide's
  `cloud-sun`, an 8-bit alpha image in `ui/assets/`, built from `kiosk/assets/weather.svg`
  by `make kiosk-icons`.

Colour comes from the widget, never from the asset: an image is drawn with
`lv_img_set_src` and then recoloured from `theme::accent()`. A palette change
therefore needs no regeneration, and the icons stay legible at any accent.

Adding artwork means a square SVG, a run of `make kiosk-icons`, and a line in
`kindIcon()`. `make kiosk-test` fails if the committed array and the SVG disagree.

## What the panel is not

- It is not themed per utility. One palette, everywhere.
- It is not responsive. One panel size, one layout, no breakpoints.
- It is not dense. If a view needs more than a title, a value and a control, it wants
  a different screen, not smaller text.
