// SPDX-FileCopyrightText: 2025 Prayag Jain <prayagjain2@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "libdrawywidgets_private_export.h"

#include <QElapsedTimer>
#include <QRect>
#include <QTimer>

class Canvas;
class ApplicationContext;
class CacheGrid;
class ItemCache;

class LIBDRAWYWIDGETS_TESTS_EXPORT RenderingContext : public QObject
{
    Q_OBJECT
public:
    explicit RenderingContext(ApplicationContext *context);
    ~RenderingContext() override;

    [[nodiscard]] Canvas *canvas() const;
    CacheGrid &cacheGrid() const;
    ItemCache &itemCache() const;

    void markForRender();
    void markForUpdate();
    /**
     * @brief repaints only a part of the canvas with the next frame
     * @param region the part, in the "view" coordinate system; regions add up until the frame
     */
    void markForUpdate(const QRect &region);

    [[nodiscard]] qreal zoomFactor() const;
    void setZoomFactor(qreal newValue);
    void updateZoomFactor(qreal newValue, QPoint center = {-1, -1});
    void zoomIn();
    void zoomOut();
    [[nodiscard]] bool canZoomIn() const;
    [[nodiscard]] bool canZoomOut() const;

    [[nodiscard]] int fps() const;

    void setCanvasBackground(const QColor &color);
    void reset();

Q_SIGNALS:
    void zoomFactorChanged(qreal newZoomFactor);
    void canvasRendered();
    void canvasUpdated();

private:
    void canvasResized();
    void scheduleFrame();
    void renderFrame();
    Canvas *m_canvas{nullptr};

    QTimer m_frameTimer; // runs only while a frame is due
    QElapsedTimer m_lastFrame;

    bool m_needsReRender{false};
    bool m_needsUpdate{false};
    bool m_needsFullUpdate{false};
    QRect m_updateRegion;

    std::unique_ptr<CacheGrid> m_cacheGrid{nullptr};
    std::unique_ptr<ItemCache> m_itemCache{nullptr};
    ApplicationContext *const m_applicationContext;
};
