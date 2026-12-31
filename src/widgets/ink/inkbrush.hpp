// SPDX-FileCopyrightText: 2026 GlassineOS contributors
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QByteArray>
#include <QColor>

#include "libdrawywidgets_private_export.h"

/**
 * What the e-ink panel draws for a stroke until Drawy's own frame arrives: Drawy's pen
 * in the terms of a glassine_ink_brush_v1. No Wayland in here, so that it can be tested.
 */
namespace Ink
{
struct Brush {
    enum class Shape : int8_t {
        None, // no preview: Drawy's frame shows what happens
        Disc,
        Dots,
        Dashes,
    };

    // the values of glassine_ink_brush_v1.blend
    enum class Blend : int8_t {
        Darken = 0,
        Lighten = 1,
        Replace = 2,
    };

    Shape shape{Shape::None};
    Blend blend{Blend::Replace};
    int grey{0}; // 0 black, 255 white

    // the dab's diameter at no and at full pressure, linear in between
    qreal minDiameter{0};
    qreal maxDiameter{0};

    // needs another brush object, not only other diameters
    [[nodiscard]] bool sameLook(const Brush &other) const
    {
        return shape == other.shape && blend == other.blend && grey == other.grey;
    }

    bool operator==(const Brush &other) const = default;
};

/**
 * @param thickness the pen's width on the screen, in the surface's coordinates
 * @param color the pen's colour, its alpha the stroke's opacity
 * @param background the canvas' colour, which a translucent stroke lets through
 * @param thinning how much the pressure changes the width (0: not at all)
 */
[[nodiscard]] LIBDRAWYWIDGETS_TESTS_EXPORT Brush penBrush(qreal thickness, const QColor &color, const QColor &background, Qt::PenStyle style, qreal thinning);

// the distance between two dabs, in diameters
[[nodiscard]] LIBDRAWYWIDGETS_TESTS_EXPORT qreal dabSpacing(Brush::Shape shape);

inline constexpr int tipSize{64};

// one dot or dash as a coverage mask of tipSize x tipSize bytes, the stroke running
// to the right; empty for a shape that needs none
[[nodiscard]] LIBDRAWYWIDGETS_TESTS_EXPORT QByteArray dabMask(Brush::Shape shape);
} // namespace Ink
