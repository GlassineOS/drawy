<!--
SPDX-FileCopyrightText: 2026 GlassineOS contributors

SPDX-License-Identifier: CC-BY-SA-4.0
-->

# Drawy Ink

Drawy Ink is GlassineOS' unofficial fork of [Drawy](https://invent.kde.org/graphics/drawy),
KDE's whiteboard, for tablets with a pen and an e-ink screen. It has its own name and app ID
(`org.glassine.DrawyInk`). The program, its settings (`drawyrc`) and the package are still
called `drawy`, so it takes the place of upstream's instead of standing beside it.

Our changes are separate commits on branch `glassine/1.1.0`, on top of upstream's tag
`v1.1.0`. Upstream's `README.md` still describes Drawy itself, and its licences apply; our
changes are GPL-3.0-or-later like the files they touch.

**Report problems with this build here, not to KDE.**

## What is different

| Change | Where |
|---|---|
| A pen's position keeps its fractions; it was rounded to whole pixels | `src/widgets/event`, `src/widgets/controller` |
| The frame timer runs only while a frame is due; it never stopped | `src/widgets/context/renderingcontext.cpp` |
| A stroke repaints only its end, the eraser only its box; each movement repainted the whole canvas | `src/widgets/tools/freeformtool.cpp`, `erasertool.cpp`, `src/gui/item/freeform.cpp` |
| Fingers pan the canvas, whatever the tool is; they drew. A tap is a click for the Selection and Text tools and does nothing for the others | `src/widgets/controller/controller.cpp`, `src/widgets/canvas` |
| Pen ink on an e-ink panel, see below | `src/widgets/ink` |
| No usage reports: they would go to KDE's server | `CMakeLists.txt` |
| A test that sends pen and touch events through the whole window | `src/widgets/autotests/penandtouchtest.cpp` |

## Pen ink

On GlassineOS the panel draws the pen's stroke itself, long before Drawy's frame arrives.
Drawy tells the compositor (`glassine_ink_v1`, version 3 or later) where and how:

- **Where:** the canvas without the bars that lie over it.
- **How:** the Freeform tool's brush, for each end of the pen.
  - Thickness with the zoom, and the width that Drawy's thinning gives each pressure.
  - Colour and opacity as the grey they make on the canvas. A translucent stroke keeps
    what is darker under it (lighter on a dark canvas).
  - Dashed and dotted lines as masks along the stroke, at QPen's lengths and gaps. A dash
    is drawn whole, so it runs ahead of the pen by up to four and a half widths.
- **No preview** for the other tools: the eraser removes whole items when the pen lifts,
  and a shape changes until then.
- **What a frame is** (version 4 or later): a step of a movement while the canvas is
  panned, a new page after a page change or a zoom.

`inkbrush.cpp` has the mapping, `glassineink.cpp` the Wayland side; `glassine-ink-v1.xml` is
a copy from GlassineOS/sway. With any other compositor all of it does nothing. The surface
comes from Qt's private `qpa/qplatformwindow_p.h`, so a new Qt version needs a rebuild.

## Building

`./build-glassine.sh` builds it on Alpine 3.24 in a container and runs all tests, as the
`glassine-build` workflow does on arm64. The Alpine package is `forks/drawy` in
[GlassineOS/packages](https://github.com/GlassineOS/packages); it takes a commit of this
repository.

For a new upstream version, put these commits on its tag, on a new branch
`glassine/<version>`.

## Upstream

None of this was sent to KDE. Drawy's `CONTRIBUTING.md` strongly discourages AI-written
code, and these changes are AI-written: the commits say so and carry
`Glassine-Upstream: not-submitted (unreviewed)`. Please don't submit them there as they are.

**Status:** tested on a PC with simulated pen and touch events, the ink also in
`sway-glassine` without a panel. Not tested on a device.

Written largely by AI agents and not reviewed by anyone who knows these subsystems well.
