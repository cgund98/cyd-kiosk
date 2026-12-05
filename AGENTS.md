# Project instructions

cyd-kiosk turns a CYD (Cheap Yellow Display) into a small always-on kiosk. It
shows a short list of glanceable utilities, such as a calendar and Home Assistant
controls, and nothing more. The display is cheap and the device is limited, so
the scope stays narrow on purpose.

Read [docs/index.md](docs/index.md) first. It names what each docs section is
for, and every page is listed in [docs/SUMMARY.md](docs/SUMMARY.md).

`docs/` is the mdBook source (`src = "."` in [docs/book.toml](docs/book.toml)).
`docs/book/` is build output and is gitignored. `docs/proposals/` holds
point-in-time proposals; it is not listed in `SUMMARY.md`, so it does not render.

## Where to read before you change something

Fill in this table as code lands. Each row names the source of truth and the page
you must update in the same change.

| You are about to change   | Read                                              | Update in the same change                    |
| ------------------------- | ------------------------------------------------- | -------------------------------------------- |
| A configuration option    | `hub/internal/factory/config.go` and `hub/internal/config/config.go` | [Configuration](docs/reference/configuration.md) |
| An event type or payload  | `hub/internal/domain/event/`                      | [Events](docs/reference/events.md) and `fixtures/events/` |
| A screen or utility       | `hub/internal/adapters/<utility>/`                | [Scope](docs/concepts/scope.md), [Tiles](docs/concepts/tiles.md), and a how-to guide |
| A kiosk screen or a tap   | `kiosk/src/ui/screen.cpp` and `kiosk/src/ui/nav.h` | [Kiosk UI](docs/reference/kiosk/ui.md)       |
| A colour, size or widget  | `kiosk/src/ui/theme.h` and `kiosk/include/lv_conf.h` | [Kiosk styling](docs/reference/kiosk/styling.md) |
| Startup wiring, a module  | `hub/cmd/hub/main.go`                             | [Hub structure](docs/reference/hub/structure.md) |
| A kiosk layer or consumer | `kiosk/src/app/consumers.cpp` and `scripts/check-kiosk-layers.sh` | [Kiosk structure](docs/reference/kiosk/structure.md) |

## Proposals

[`docs/proposals/`](docs/proposals/README.md) holds point-in-time proposals. They
are arguments for a change, not documentation. Nothing there is assumed to match
the code, and the book does not include them.

- **Write a new proposal** by copying
  [`docs/proposals/template/proposal.md`](docs/proposals/template/proposal.md)
  into `docs/proposals/NNNN_short_slug/`. Take the next free number.
- **Do not edit a proposal to match the code.** When the change lands, fold the
  outcome into `docs/` and add a status line at the top of the proposal
  saying where it went.
- **Link forward, not back.** A superseded proposal links to the one that
  replaced it. Leave the old text alone.

## Keep the docs current

The docs are part of the change, not a follow-up. When a change makes a page
wrong, fix the page in the same commit. A page that describes an intention the
code does not implement is worse than no page.

- **Match the section to the need.** `tutorials/` teaches, `how-to/` finishes a
  task, `reference/` states facts, `concepts/` covers why (Diátaxis Explanation).
  A page that does two of those is two pages.
- **List every page in [SUMMARY.md](docs/SUMMARY.md).** A page that is not
  listed does not render.
- **Link with relative paths.** Run `make docs-check` after adding or moving a
  page. It fails on a target that does not exist.
- **Write what the code does.** When a page and the code disagree, fix the page,
  or change the code and say which. A proposal is the one exception: it records
  what was decided then, and it is not corrected when the code moves.
- **Fold accepted proposals into the book.** A change that came from
  [`docs/proposals/`](docs/proposals/README.md) updates the matching page under
  `docs/` in the same change that lands the code.
- **Update the opening paragraph when the purpose shifts.** It lives in
  [index.md](docs/index.md), [README.md](README.md), and
  [docs/book.toml](docs/book.toml). Keep all three in step.
- **Match the neighbours.** Sentence-case headings, one job per page, no page that
  is only a list of links. Read a neighbouring page before adding prose.
- **README.md stays short.** It says what the project is and links into the four
  sections. Detail belongs in `docs/`.

## Writing

Write for someone who wants the result, not a tour of the code. Name the specific
thing, cut the padding, and prefer `is` and `has` over rephrased substitutes.

## Reference links

- [Diátaxis](https://diataxis.fr) — the four kinds of documentation and how to
  tell them apart.
- [Diátaxis map](https://diataxis.fr/map/) — pick the right section for a page.
- [mdBook guide](https://rust-lang.github.io/mdBook/) — `SUMMARY.md`, themes, and
  the build.
- [mdBook configuration](https://rust-lang.github.io/mdBook/format/configuration/index.html)
  — every key in `docs/book.toml`.
- [CommonMark spec](https://spec.commonmark.org/) — the markdown mdBook parses.

## Commands

| Task             | Command              |
| ---------------- | -------------------- |
| Build the docs   | `make docs`          |
| Serve the docs   | `make docs-serve`    |
| Check doc links  | `make docs-check`    |
| Build the hub    | `make hub-build`      |
| Test the hub     | `make hub-test`       |
| Run the hub      | `make hub-run`        |
| Test the kiosk   | `make kiosk-test`     |
| Check kiosk layers | `make kiosk-lint`   |
| Regenerate the grid icons | `make kiosk-icons` |
| Build the firmware | `cd kiosk && pio run` |
| Flash the firmware | `make kiosk-flash` |
| Watch the serial log | `make kiosk-monitor` |

CI runs `make docs-check` and `make docs` on any change under `docs/`, in
[.github/workflows/docs.yml](.github/workflows/docs.yml).
