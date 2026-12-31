/*
 * SPDX-FileCopyrightText: 2026 GlassineOS contributors
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#pragma once
#include <QObject>
#include <memory>

class ApplicationContext;
class Canvas;
class MainWindow;
class QPointingDevice;

// the whole window, with pen and touch events as the window system sends them
class PenAndTouchTest : public QObject
{
    Q_OBJECT
public:
    explicit PenAndTouchTest(QObject *parent = nullptr);
    ~PenAndTouchTest() override;

private Q_SLOTS:
    void initTestCase();
    void init();
    void cleanupTestCase();

    void penShouldKeepFractionalPositions();
    void strokeShouldRepaintOnlyItsEnd();
    void partialRepaintsShouldMatchFullOnes();
    void idleWindowShouldNotRunTheFrameTimer();
    void updateRegionsShouldAddUp();
    void fingerShouldPan();
    void secondFingerShouldNotMakeTheCanvasJump();
    void fingerShouldNotPanUnderAStroke();
    void tapShouldSelect();

private:
    void pen(const QPointF &pos, bool down, qreal pressure = 0.5);
    void settle();

    std::unique_ptr<MainWindow> m_window;
    ApplicationContext *m_context{nullptr};
    Canvas *m_canvas{nullptr};
    QPointingDevice *m_touchscreen{nullptr};
};
