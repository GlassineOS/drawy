/*
 * SPDX-FileCopyrightText: 2026 GlassineOS contributors
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "penandtouchtest.hpp"

#include "canvas/canvas.hpp"
#include "components/toolbar.hpp"
#include "context/applicationcontext.hpp"
#include "context/renderingcontext.hpp"
#include "context/selectioncontext.hpp"
#include "context/spatialcontext.hpp"
#include "context/uicontext.hpp"
#include "data-structures/quadtree.hpp"
#include "item/freeform.hpp"
#include "window/window.hpp"

#include <KLocalizedString>
#include <QPaintEvent>
#include <QStandardPaths>
#include <QTest>
#include <QTimer>
#include <cmath>
#include <private/qhighdpiscaling_p.h>
#include <qpa/qwindowsysteminterface_p.h>
#include <qpa/qwindowsysteminterface.h>

QTEST_MAIN(PenAndTouchTest)
using namespace Qt::Literals::StringLiterals;

namespace
{
class Counter : public QObject
{
public:
    explicit Counter(QObject *watched)
        : m_watched{watched}
    {
        qApp->installEventFilter(this);
    }

    bool eventFilter(QObject *object, QEvent *event) override
    {
        if (event->type() == QEvent::Paint && object == m_watched) {
            const QRect rect{static_cast<QPaintEvent *>(event)->region().boundingRect()};
            paints++;
            largest = qMax(largest, qint64{rect.width()} * rect.height());
            painted |= rect;
        }
        if (event->type() == QEvent::Timer) {
            const auto *timer{qobject_cast<QTimer *>(object)};
            if (timer && timer->interval() < 100) {
                fastTimers++;
            }
        }
        return false;
    }

    int paints{0};
    int fastTimers{0};
    qint64 largest{0};
    QRect painted;

private:
    QObject *const m_watched;
};

QPointF wave(int i)
{
    return {300.0 + i * 2.3, 300.0 + 60.0 * std::sin(i / 9.0)};
}

QList<std::shared_ptr<FreeformItem>> strokes(ApplicationContext *context)
{
    QList<std::shared_ptr<FreeformItem>> result;
    const auto items{context->spatialContext()->quadtree().getAllItems()};
    for (const auto &item : items) {
        if (auto stroke{std::dynamic_pointer_cast<FreeformItem>(item)}) {
            result.push_back(stroke);
        }
    }
    return result;
}
}

PenAndTouchTest::PenAndTouchTest(QObject *parent)
    : QObject{parent}
{
}

PenAndTouchTest::~PenAndTouchTest() = default;

void PenAndTouchTest::initTestCase()
{
    KLocalizedString::setApplicationDomain("drawy");
    QStandardPaths::setTestModeEnabled(true);
    m_touchscreen = QTest::createTouchDevice();
    // as on X11 and Wayland: Qt makes mouse events of the pen's
    QWindowSystemInterfacePrivate::TabletEvent::setPlatformSynthesizesMouse(false);

    // one window for all: the icon manager doesn't outlive a second one
    m_window = std::make_unique<MainWindow>();
    m_window->resize(1000, 700);
    m_window->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_window.get()));
    m_context = m_window->findChild<ApplicationContext *>();
    QVERIFY(m_context);
    m_canvas = m_context->renderingContext()->canvas();
}

void PenAndTouchTest::init()
{
    m_context->spatialContext()->reset();
    m_context->uiContext()->toolBar()->changeTool(Tool::Type::Freeform);
    // more than a double click's time after the last test
    QTest::qWait(350);
}

void PenAndTouchTest::cleanupTestCase()
{
    m_window.reset();
}

void PenAndTouchTest::settle()
{
    QTest::qWait(100);
}

void PenAndTouchTest::pen(const QPointF &pos, bool down, qreal pressure)
{
    static const QPointingDevice stylus{u"test pen"_s,
                                        4711,
                                        QInputDevice::DeviceType::Stylus,
                                        QPointingDevice::PointerType::Pen,
                                        QInputDevice::Capability::Position | QInputDevice::Capability::Pressure,
                                        1,
                                        1};
    static ulong time{1000};
    // the window system's pixels, which QT_SCALE_FACTOR makes smaller than Qt's
    QWindow *window{m_window->windowHandle()};
    const QPointF local{m_canvas->mapTo(m_window.get(), pos)};
    QWindowSystemInterface::handleTabletEvent(window,
                                              time += 5,
                                              &stylus,
                                              QHighDpi::toNativeLocalPosition(local, window),
                                              QHighDpi::toNativeGlobalPosition(m_window->mapToGlobal(local), window),
                                              down ? Qt::LeftButton : Qt::NoButton,
                                              down ? pressure : 0.0,
                                              0,
                                              0,
                                              0,
                                              0,
                                              0);
    QCoreApplication::processEvents();
}

void PenAndTouchTest::penShouldKeepFractionalPositions()
{
    pen({300.25, 300.75}, true);
    pen({310.5, 305.25}, true);
    pen({320.375, 311.625}, true);
    pen({320.375, 311.625}, false);
    settle();

    const auto items{strokes(m_context)};
    QCOMPARE(items.size(), 1);
    const auto &points{items.constFirst()->points()};
    QVERIFY(points.size() >= 3);
    const qreal scale{m_canvas->scale()};
    QCOMPARE(points.at(0), QPointF(300.25, 300.75) * scale);
    QCOMPARE(points.at(1), QPointF(310.5, 305.25) * scale);
}

void PenAndTouchTest::strokeShouldRepaintOnlyItsEnd()
{
    for (int i = 0; i < 120; i++) {
        pen(wave(i), true);
    }
    settle();

    Counter counter{m_canvas};
    for (int i = 120; i < 130; i++) {
        pen(wave(i), true);
        QTest::qWait(20);
    }
    const qint64 canvasArea{qint64{m_canvas->width()} * m_canvas->height()};
    qInfo() << "largest repaint" << counter.largest << "of" << canvasArea << "px";
    pen(wave(130), false);
    QVERIFY(counter.paints > 0);
    QVERIFY(counter.largest < canvasArea / 10);
}

void PenAndTouchTest::partialRepaintsShouldMatchFullOnes()
{
    const auto draw = [this](bool full) {
        for (int i = 0; i < 175; i++) {
            if (full) {
                m_canvas->setOverlayBg(m_canvas->overlayBg());
            }
            pen(wave(i), true, 0.3 + 0.6 * std::abs(std::sin(i / 20.0)));
        }
        const QImage result{m_canvas->overlayPixmap().toImage()};
        pen(wave(175), false);
        settle();
        return result;
    };

    const QImage partial{draw(false)};
    const QImage full{draw(true)};
    QVERIFY(partial != QImage(partial.size(), partial.format()) && partial.pixelColor(wave(20).toPoint() * m_canvas->scale()).alpha() == 255);
    QCOMPARE(partial, full);
}

void PenAndTouchTest::idleWindowShouldNotRunTheFrameTimer()
{
    Counter counter{m_canvas};
    QTest::qWait(500);
    qInfo() << "frame timer ran" << counter.fastTimers << "times in 500 ms";
    QCOMPARE(counter.fastTimers, 0);

    // and it starts again
    m_context->renderingContext()->markForUpdate();
    QTRY_VERIFY(counter.paints > 0);
}

void PenAndTouchTest::updateRegionsShouldAddUp()
{
    auto *rendering{m_context->renderingContext()};
    const qreal scale{m_canvas->scale()};
    {
        Counter counter{m_canvas};
        rendering->markForUpdate(QRect{QPoint{200, 200} * scale, QSize{10, 10} * scale});
        rendering->markForUpdate(QRect{QPoint{400, 300} * scale, QSize{10, 10} * scale});
        settle();
        QVERIFY(counter.painted.contains(QRect(200, 200, 210, 110)));
        QVERIFY(counter.painted.width() < 250);
    }
    {
        Counter counter{m_canvas};
        rendering->markForUpdate();
        rendering->markForUpdate(QRect{400, 300, 10, 10});
        settle();
        QVERIFY(counter.painted.contains(m_canvas->rect().adjusted(1, 1, -1, -1)));
    }
}

void PenAndTouchTest::fingerShouldPan()
{
    const QPointF before{m_context->spatialContext()->offsetPos()};
    QTest::touchEvent(m_canvas, m_touchscreen).press(0, {280, 300});
    QTest::touchEvent(m_canvas, m_touchscreen).move(0, {320, 320});
    QTest::touchEvent(m_canvas, m_touchscreen).move(0, {380, 340});
    QTest::touchEvent(m_canvas, m_touchscreen).release(0, {380, 340});
    settle();

    QCOMPARE(m_context->spatialContext()->offsetPos() - before, QPointF(-100, -40) * m_canvas->scale());
    QVERIFY(strokes(m_context).isEmpty());
}

void PenAndTouchTest::secondFingerShouldNotMakeTheCanvasJump()
{
    const QPointF before{m_context->spatialContext()->offsetPos()};
    auto fingers{QTest::touchEvent(m_canvas, m_touchscreen, false)};
    fingers.press(0, {280, 300}).commit();
    fingers.move(0, {330, 300}).commit();
    fingers.stationary(0).press(1, {350, 380}).commit();
    fingers.move(0, {340, 300}).move(1, {360, 380}).commit();
    fingers.release(0, {340, 300}).stationary(1).commit();
    fingers.move(1, {370, 380}).commit();
    fingers.release(1, {370, 380}).commit();
    settle();

    QCOMPARE(m_context->spatialContext()->offsetPos() - before, QPointF(-70, 0) * m_canvas->scale());
}

void PenAndTouchTest::fingerShouldNotPanUnderAStroke()
{
    const QPointF before{m_context->spatialContext()->offsetPos()};
    pen({300, 300}, true);
    pen({310, 310}, true);
    QTest::touchEvent(m_canvas, m_touchscreen).press(0, {280, 380});
    QTest::touchEvent(m_canvas, m_touchscreen).move(0, {380, 380});
    pen({320, 320}, true);
    QTest::touchEvent(m_canvas, m_touchscreen).release(0, {380, 380});
    pen({320, 320}, false);
    settle();

    QCOMPARE(m_context->spatialContext()->offsetPos(), before);
    QCOMPARE(strokes(m_context).size(), 1);
}

void PenAndTouchTest::tapShouldSelect()
{
    for (int i = 0; i < 30; i++) {
        pen(wave(i), true);
    }
    pen(wave(30), false);
    settle();

    const auto tap = [this](const QPoint &pos) {
        QTest::touchEvent(m_canvas, m_touchscreen).press(0, pos);
        QTest::touchEvent(m_canvas, m_touchscreen).release(0, pos);
        settle();
    };

    tap(wave(15).toPoint());
    QCOMPARE(strokes(m_context).size(), 1); // no dot
    m_context->uiContext()->toolBar()->changeTool(Tool::Type::Selection);
    settle();
    tap(wave(15).toPoint());
    QCOMPARE(m_context->selectionContext()->selectedItems().size(), 1);
}

#include "moc_penandtouchtest.cpp"
