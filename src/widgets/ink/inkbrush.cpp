// SPDX-FileCopyrightText: 2026 GlassineOS contributors
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "inkbrush.hpp"

#include <algorithm>
#include <cmath>

namespace
{
// QPen's patterns with round caps, in pen widths: a dash's own length (the caps come on
// top) and the distance from one start to the next
struct Pattern {
    qreal length;
    qreal period;

    // The panel centres a mask on the path, and the first one on the stroke's start. The
    // dash starts there, so it lies in the mask's right half, and the mask is twice as
    // wide as the dash's far end is away.
    [[nodiscard]] constexpr qreal maskSide() const
    {
        return 2.0 * (length + 0.5);
    }
};
constexpr Pattern dots{1.0, 3.0};
constexpr Pattern dashes{4.0, 6.0};

qreal luminance(const QColor &color)
{
    return 0.2126 * color.redF() + 0.7152 * color.greenF() + 0.0722 * color.blueF();
}
} // namespace

namespace Ink
{
Brush penBrush(const qreal thickness, const QColor &color, const QColor &background, const Qt::PenStyle style, const qreal thinning)
{
    Brush brush;
    if (thickness <= 0 || color.alpha() == 0 || style == Qt::NoPen) {
        return brush;
    }

    const qreal paper{luminance(background)};
    const qreal ink{paper + (luminance(color) - paper) * color.alphaF()};
    brush.grey = std::clamp(qRound(ink * 255), 0, 255);

    // Dabs overlap, so their own opacity would add up along the stroke; Drawy's doesn't.
    // The mixed grey stands for it, and what is already darker (or lighter, on a dark
    // canvas) shows through.
    if (color.alpha() < 255) {
        brush.blend = ink <= paper ? Brush::Blend::Darken : Brush::Blend::Lighten;
    }

    if (style == Qt::SolidLine) {
        // Common::Utils::Freehand::getStrokeRadius at pressure 0 and 1
        brush.shape = Brush::Shape::Disc;
        brush.minDiameter = thickness * std::max(0.0, 1.0 - thinning);
        brush.maxDiameter = thickness * std::max(0.0, 1.0 + thinning);
        return brush;
    }

    // drawn by a QPen, whose width the pressure doesn't change
    brush.shape = style == Qt::DotLine ? Brush::Shape::Dots : Brush::Shape::Dashes;
    brush.minDiameter = brush.maxDiameter = thickness * (style == Qt::DotLine ? dots : dashes).maskSide();
    return brush;
}

qreal dabSpacing(const Brush::Shape shape)
{
    switch (shape) {
    case Brush::Shape::Dots:
        return dots.period / dots.maskSide();
    case Brush::Shape::Dashes:
        return dashes.period / dashes.maskSide();
    default:
        return 0.2;
    }
}

QByteArray dabMask(const Brush::Shape shape)
{
    if (shape != Brush::Shape::Dots && shape != Brush::Shape::Dashes) {
        return {};
    }

    const Pattern &pattern{shape == Brush::Shape::Dots ? dots : dashes};
    const qreal unit{pattern.maskSide() / tipSize}; // pen widths per mask pixel
    constexpr int samples{4};

    QByteArray mask{tipSize * tipSize, '\0'};
    for (int row = 0; row < tipSize; row++) {
        for (int column = 0; column < tipSize; column++) {
            int hits{0};
            for (int s = 0; s < samples * samples; s++) {
                const qreal x{(column + (s % samples + 0.5) / samples - tipSize / 2.0) * unit};
                const qreal y{(row + (s / samples + 0.5) / samples - tipSize / 2.0) * unit};
                hits += std::hypot(x - std::clamp(x, 0.0, pattern.length), y) <= 0.5 ? 1 : 0;
            }
            mask[row * tipSize + column] = static_cast<char>(hits * 255 / (samples * samples));
        }
    }
    return mask;
}
} // namespace Ink
