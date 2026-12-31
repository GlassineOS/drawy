// SPDX-FileCopyrightText: 2025 Prayag Jain <prayagjain2@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QMouseEvent>
#include <QNativeGestureEvent>
#include <QObject>
#include <memory>

#include "tools/tool.hpp"
class ApplicationContext;
class Item;

class QTouchEvent;

class Controller : public QObject
{
    Q_OBJECT

public:
    explicit Controller(ApplicationContext *context, QObject *parent = nullptr);
    ~Controller() override;

    void mousePressed(QMouseEvent *event);
    void mouseMoved(QMouseEvent *event);
    void mouseReleased(QMouseEvent *event);
    void mouseDoubleClick(QMouseEvent *event);
    void mouseTripleClick(QMouseEvent *event);
    void keyPressed(QKeyEvent *event);
    void keyReleased(QKeyEvent *event);
    void inputMethodInvoked(QInputMethodEvent *event);
    void inputMethodQueryInvoked(Qt::InputMethodQuery query, QVariant *value);
    void tablet(QTabletEvent *event);
    void touch(QTouchEvent *event);
    void wheel(QWheelEvent *event);
    void nativeGesture(QNativeGestureEvent *event);
    void leave(QEvent *event);
    void dragEnter(QDragEnterEvent *event);
    void dragMove(QDragMoveEvent *event);
    void dragLeave();
    void drop();
    void applicationStateChanged(Qt::ApplicationState state);

    // what the pen's tip or its eraser end does when it touches the canvas
    [[nodiscard]] Tool::Type toolOfPen(bool eraserEnd) const;

private:
    void renderZoom();
    void touchTap(const QPointF &pos, Qt::KeyboardModifiers modifiers);
    void zoomAt(const QPoint &pos, int delta);
    ApplicationContext *const m_context;
    qint64 m_lastTime{};
    qint64 m_lastClickTime{};
    int m_clickCount{}; // for double/triple clicks

    QTimer *const m_zoomTimer;
    QPixmap m_zoomPixmap{};
    QPointF m_zoomPixmapOffsetPos{};
    QPointF m_zoomLastPos{};
    int m_zoomDelta{0};

    QList<std::shared_ptr<Item>> m_droppedItems;

    bool m_mouseMoved{false};
    bool m_movingWithMiddleClick{false};
    bool m_spacePanActive{false};
    Tool::Type m_spacePanPreviousTool{Tool::Type::Selection};

    bool m_usingStylusEraser{false};
    Tool::Type m_stashedTool{Tool::Type::Eraser};

    // fingers pan the canvas; a tap is a click for the tools that select
    enum class TouchState : int8_t {
        Ignored = 0,
        Tap,
        Pan,
    };
    TouchState m_touchState{TouchState::Ignored};
    QPointF m_touchAnchor; // the fingers' centre when they last changed, in widget coordinates
    QPointF m_touchOffsetPos; // the canvas' offset then
    QPointF m_lastTapPos;
    bool m_pointerDown{false}; // the pen or a mouse button

    bool m_zoomInProgress{false};
    qreal m_pinchAccumulator{0.0};
};
