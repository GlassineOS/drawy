<!--
SPDX-FileCopyrightText: 2026 GlassineOS contributors

SPDX-License-Identifier: CC-BY-SA-4.0
-->

# GlassineOS Drawy

An unofficial fork of [Drawy](https://invent.kde.org/graphics/drawy), KDE's whiteboard, for
tablets with a pen and an e-ink screen. Our changes are separate commits on branch
`glassine/1.1.0`, on top of upstream's tag `v1.1.0`. Upstream's `README.md` still describes
Drawy itself, and its licences apply; our changes are GPL-3.0-or-later like the files they
touch.

**Report problems with this build here, not to KDE.**

## What is different

| Change | Where |
|---|---|
| A pen's position keeps its fractions; it was rounded to whole pixels | `src/widgets/event`, `src/widgets/controller` |
| The frame timer runs only while a frame is due; it never stopped | `src/widgets/context/renderingcontext.cpp` |
| A stroke repaints only its end, the eraser only its box; each movement repainted the whole canvas | `src/widgets/tools/freeformtool.cpp`, `erasertool.cpp`, `src/gui/item/freeform.cpp` |
| Fingers pan the canvas, whatever the tool is; they drew. A tap is a click for the Selection and Text tools and does nothing for the others | `src/widgets/controller/controller.cpp`, `src/widgets/canvas` |
| A test that sends pen and touch events through the whole window | `src/widgets/autotests/penandtouchtest.cpp` |

Not here yet: the pen's ink preview on the panel (`glassine_ink_v1`, GlassineOS/protocols),
and a name and app ID of its own.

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

**Status:** tested on a PC with simulated pen and touch events, not on a device.

Written largely by AI agents and not reviewed by anyone who knows these subsystems well.
