// SPDX-FileCopyrightText: 2026 GlassineOS contributors
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QObject>
#include <QPointF>
#include <QRegion>
#include <QTimer>
#include <array>
#include <memory>
#include <optional>

#include "inkbrush.hpp"
#include "libdrawywidgets_private_export.h"

class ApplicationContext;
class Controller;
class Page;

/**
 * Pen ink on an e-ink panel (glassine_ink_v1, GlassineOS). The panel draws the pen's
 * stroke itself, long before Drawy's frame arrives. This tells the compositor where on
 * the window the pen draws (the canvas without the bars over it), which brush looks like
 * the pen that is set, and whether a frame is a step of a movement or a new page.
 *
 * Does nothing with any other compositor.
 */
class LIBDRAWYWIDGETS_TESTS_EXPORT GlassineInk : public QObject
{
    Q_OBJECT
public:
    // the ends of a pen, as in glassine_ink_surface_v1.tool
    enum class PenEnd : int8_t {
        Tip = 0,
        Eraser = 1,
    };

    // the values of glassine_ink_surface_v1.content
    enum class Content : int8_t {
        None = 0,
        Page = 1,
        Motion = 2,
    };

    explicit GlassineInk(ApplicationContext *context, Controller *controller, QWidget *window);
    ~GlassineInk() override;

    // where the pen draws, in the window's coordinates
    [[nodiscard]] QRegion area() const;
    [[nodiscard]] Ink::Brush brush(PenEnd end) const;
    // what the picture rendered last is, compared to the one before it
    [[nodiscard]] Content content() const;

    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    struct Connection;
    struct Surface;

    void update(); // sends what changed
    void updateSoon();
    void surfaceDestroyed();
    void canvasRendered();
    void canvasPainting();
    [[nodiscard]] bool ensureSurface();

    ApplicationContext *const m_context;
    Controller *const m_controller;
    QWidget *const m_window;
    QTimer m_updateTimer;

    // what the last rendered picture showed
    struct View {
        const Page *page;
        QPointF offsetPos;
        qreal zoom;
    };
    std::optional<View> m_view;
    Content m_content{Content::None};

    std::unique_ptr<Connection> m_connection; // null: not that compositor
    std::unique_ptr<Surface> m_surface;
};
