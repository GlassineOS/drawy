/*
 * SPDX-FileCopyrightText: 2026 GlassineOS contributors
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "glassineinktest.hpp"

#include "canvas/canvas.hpp"
#include "components/toolbar.hpp"
#include "context/applicationcontext.hpp"
#include "context/renderingcontext.hpp"
#include "context/spatialcontext.hpp"
#include "context/uicontext.hpp"
#include "drawyglobalconfig.h"
#include "ink/glassineink.hpp"
#include "ink/inkbrush.hpp"
#include "item/freeform.hpp"
#include "page/page.hpp"
#include "page/pagemanager.hpp"
#include "properties/widgets/propertymanager.hpp"
#include "properties/widgets/propertywidget.hpp"
#include "window/window.hpp"

#include <KLocalizedString>
#include <QAbstractButton>
#include <QPainter>
#include <QStandardPaths>
#include <QTabletEvent>
#include <QTest>

QTEST_MAIN(GlassineInkTest)
using namespace Qt::Literals::StringLiterals;
using Ink::Brush;

namespace
{
constexpr QColor white{255, 255, 255};

void sendPen(Canvas *canvas, const QPointingDevice::PointerType end)
{
    const QPointingDevice device{u"test pen"_s, 1, QInputDevice::DeviceType::Stylus, end, QInputDevice::Capability::Position, 1, 0};
    const QPointF pos{500, 500};
    QTabletEvent event{QEvent::TabletMove, &device, pos, canvas->mapToGlobal(pos), 0, 0, 0, 0, 0, 0, Qt::NoModifier, Qt::NoButton, Qt::NoButton};
    QCoreApplication::sendEvent(canvas, &event);
}
}

GlassineInkTest::GlassineInkTest(QObject *parent)
    : QObject{parent}
{
}

GlassineInkTest::~GlassineInkTest() = default;

void GlassineInkTest::initTestCase()
{
    KLocalizedString::setApplicationDomain("drawy");
    QStandardPaths::setTestModeEnabled(true);

    m_window = std::make_unique<MainWindow>();
    m_window->resize(1000, 700);
    m_window->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_window.get()));
    m_context = m_window->findChild<ApplicationContext *>();
    m_ink = m_window->findChild<GlassineInk *>();
    QVERIFY(m_context);
    QVERIFY(m_ink);
}

void GlassineInkTest::init()
{
    m_context->renderingContext()->updateZoomFactor(1);
    m_context->uiContext()->toolBar()->changeTool(Tool::Type::Freeform);
    QTest::qWait(100);
}

void GlassineInkTest::cleanupTestCase()
{
    m_window.reset();
}

void GlassineInkTest::solidPenShouldBeAsWideAsDrawysStroke_data()
{
    QTest::addColumn<qreal>("pressure");
    QTest::newRow("no pressure") << 0.0;
    QTest::newRow("light") << 0.25;
    QTest::newRow("half") << 0.5;
    QTest::newRow("full") << 1.0;
}

void GlassineInkTest::solidPenShouldBeAsWideAsDrawysStroke()
{
    QFETCH(qreal, pressure);
    constexpr int thickness{10};

    FreeformItem item;
    item.setProperty(Property::Type::StrokeWidth, Property{thickness, Property::Type::StrokeWidth});
    item.setSimulatePressure(false);
    for (int x = 0; x <= 200; x += 5) {
        item.addPoint(QPointF(x, 0), pressure);
    }
    item.finalizeStroke();

    const Brush brush{Ink::penBrush(thickness, Qt::black, white, Qt::SolidLine, DrawyGlobalConfig::self()->thinning())};
    QCOMPARE(brush.shape, Brush::Shape::Disc);
    const qreal diameter{brush.minDiameter + (brush.maxDiameter - brush.minDiameter) * pressure};
    QVERIFY2(std::abs(item.boundingBox().height() - diameter) < 0.1, qPrintable(u"%1, not %2"_s.arg(diameter).arg(item.boundingBox().height())));
}

void GlassineInkTest::colorShouldBecomeGrey_data()
{
    QTest::addColumn<QColor>("color");
    QTest::addColumn<QColor>("background");
    QTest::addColumn<int>("grey");
    QTest::addColumn<int>("blend");

    const auto replace{static_cast<int>(Brush::Blend::Replace)};
    const auto darken{static_cast<int>(Brush::Blend::Darken)};
    const auto lighten{static_cast<int>(Brush::Blend::Lighten)};
    QTest::newRow("black") << QColor{0, 0, 0} << white << 0 << replace;
    QTest::newRow("white covers ink") << white << white << 255 << replace;
    QTest::newRow("red") << QColor{255, 0, 0} << white << 54 << replace;
    QTest::newRow("half black keeps ink") << QColor{0, 0, 0, 128} << white << 127 << darken;
    QTest::newRow("half white on black") << QColor{255, 255, 255, 128} << QColor{0, 0, 0} << 128 << lighten;
}

void GlassineInkTest::colorShouldBecomeGrey()
{
    QFETCH(QColor, color);
    QFETCH(QColor, background);
    const Brush brush{Ink::penBrush(5, color, background, Qt::SolidLine, 0.5)};
    QTEST(brush.grey, "grey");
    QTEST(static_cast<int>(brush.blend), "blend");
}

void GlassineInkTest::dashesShouldLieWhereAPenDrawsThem_data()
{
    QTest::addColumn<Qt::PenStyle>("style");
    QTest::newRow("dots") << Qt::DotLine;
    QTest::newRow("dashes") << Qt::DashLine;
}

// stamps the masks as the panel does along a straight line and compares with QPen
void GlassineInkTest::dashesShouldLieWhereAPenDrawsThem()
{
    QFETCH(Qt::PenStyle, style);
    constexpr qreal thickness{10};
    constexpr QPointF start{100, 100};
    constexpr qreal length{590};

    QImage drawn{800, 200, QImage::Format_Grayscale8};
    drawn.fill(Qt::white);
    {
        QPainter painter{&drawn};
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen{Qt::black, thickness, style, Qt::RoundCap});
        painter.drawLine(start, start + QPointF{length, 0});
    }

    const Brush brush{Ink::penBrush(thickness, Qt::black, white, style, 0.5)};
    QCOMPARE(brush.minDiameter, brush.maxDiameter);
    const qreal side{brush.maxDiameter};
    const QByteArray mask{Ink::dabMask(brush.shape)};
    QCOMPARE(mask.size(), Ink::tipSize * Ink::tipSize);

    QImage stamped{drawn.size(), QImage::Format_Grayscale8};
    stamped.fill(Qt::white);
    for (qreal at = 0; at <= length; at += side * Ink::dabSpacing(brush.shape)) {
        for (int y = 0; y < stamped.height(); y++) {
            for (int x = 0; x < stamped.width(); x++) {
                const int column{qFloor((x + 0.5 - start.x() - at + side / 2) / side * Ink::tipSize)};
                const int row{qFloor((y + 0.5 - start.y() + side / 2) / side * Ink::tipSize)};
                if (column >= 0 && column < Ink::tipSize && row >= 0 && row < Ink::tipSize
                    && static_cast<uchar>(mask[row * Ink::tipSize + column]) >= 128) {
                    stamped.scanLine(y)[x] = 0;
                }
            }
        }
    }

    // the mask is coarser than the line: its edges may be a pixel off, nothing else
    const auto isInk = [](const QImage &image, int x, int y) {
        return image.constScanLine(y)[x] < 128;
    };
    int inked{0};
    int wrong{0};
    for (int y = 1; y < drawn.height() - 1; y++) {
        for (int x = 1; x < drawn.width() - 1; x++) {
            const bool ink{isInk(drawn, x, y)};
            inked += ink;
            if (ink == isInk(stamped, x, y)) {
                continue;
            }
            bool atEdge{false};
            for (int i = 0; i < 9; i++) {
                atEdge |= isInk(drawn, x + i % 3 - 1, y + i / 3 - 1) != ink;
            }
            wrong += !atEdge;
        }
    }
    QVERIFY(inked > 2000);
    QCOMPARE(wrong, 0);
}

void GlassineInkTest::areaShouldLeaveOutTheBars()
{
    const QWidget *toolBar{m_context->uiContext()->toolBar()};
    const QRect bar{toolBar->mapTo(m_window.get(), QPoint{0, 0}), toolBar->size()};
    QVERIFY(toolBar->isVisible());
    QVERIFY(!m_ink->area().intersects(bar));
    QVERIFY(m_ink->area().contains(QPoint{600, 400}));

    // something else over the canvas, for as long as it is shown
    QWidget panel{m_window.get()};
    panel.setGeometry(550, 350, 100, 100);
    panel.show();
    QVERIFY(!m_ink->area().contains(QPoint{600, 400}));
    panel.hide();
    QVERIFY(m_ink->area().contains(QPoint{600, 400}));
}

void GlassineInkTest::brushShouldFollowToolPropertiesAndZoom()
{
    using enum GlassineInk::PenEnd;
    auto *properties{m_context->uiContext()->propertyManager()};
    properties->widget(Property::Type::StrokeWidth)->setValue(4);
    properties->widget(Property::Type::Opacity)->setValue(255);
    const qreal scale{m_context->renderingContext()->canvas()->scale()};

    Brush brush{m_ink->brush(Tip)};
    QCOMPARE(brush.shape, Brush::Shape::Disc);
    QCOMPARE(brush.maxDiameter, 4 * 1.5 / scale);

    m_context->renderingContext()->updateZoomFactor(2);
    QTest::qWait(400);
    QCOMPARE(m_ink->brush(Tip).maxDiameter, brush.maxDiameter * m_context->renderingContext()->zoomFactor());

    // the buttons themselves: a click has to reach the panel too
    const auto clickStyle = [properties](const QString &button) {
        properties->widget(Property::Type::StrokeStyle)->widget()->findChild<QAbstractButton *>(button)->click();
        QTest::qWait(50);
    };
    clickStyle(u"dotLineButton"_s);
    QCOMPARE(m_ink->brush(Tip).shape, Brush::Shape::Dots);
    clickStyle(u"dashLineButton"_s);
    QCOMPARE(m_ink->brush(Tip).shape, Brush::Shape::Dashes);
    clickStyle(u"solidButton"_s);
    QCOMPARE(m_ink->brush(Tip).shape, Brush::Shape::Disc);

    for (const auto tool : {Tool::Type::Selection, Tool::Type::Eraser, Tool::Type::Rectangle, Tool::Type::Text, Tool::Type::Move}) {
        m_context->uiContext()->toolBar()->changeTool(tool);
        QCOMPARE(m_ink->brush(Tip).shape, Brush::Shape::None);
    }
}

void GlassineInkTest::penEndsShouldHaveTheirOwnTools()
{
    using enum GlassineInk::PenEnd;
    auto *canvas{m_context->renderingContext()->canvas()};
    QCOMPARE(m_ink->brush(Tip).shape, Brush::Shape::Disc);
    QCOMPARE(m_ink->brush(Eraser).shape, Brush::Shape::None);

    // the eraser end is near: Drawy has switched its tool, the tip still draws
    sendPen(canvas, QPointingDevice::PointerType::Eraser);
    QCOMPARE(m_context->uiContext()->toolBar()->curTool().type(), Tool::Type::Eraser);
    QCOMPARE(m_ink->brush(Tip).shape, Brush::Shape::Disc);
    QCOMPARE(m_ink->brush(Eraser).shape, Brush::Shape::None);

    sendPen(canvas, QPointingDevice::PointerType::Pen);
    QCOMPARE(m_context->uiContext()->toolBar()->curTool().type(), Tool::Type::Freeform);
    QCOMPARE(m_ink->brush(Tip).shape, Brush::Shape::Disc);
}

void GlassineInkTest::contentShouldTellPanningFromPages()
{
    auto *renderingContext{m_context->renderingContext()};
    auto *canvas{renderingContext->canvas()};
    QList<GlassineInk::Content> painted;
    // before the ink clears it: this connection is made later, so look at the render instead
    connect(renderingContext, &RenderingContext::canvasRendered, this, [&]() {
        painted.push_back(m_ink->content());
    });
    const auto render = [&]() {
        painted.clear();
        renderingContext->markForRender();
        renderingContext->markForUpdate();
        QTest::qWait(100);
    };

    render();
    QCOMPARE(painted.constLast(), GlassineInk::Content::None);

    m_context->spatialContext()->setOffsetPos(m_context->spatialContext()->offsetPos() + QPointF{40, 0});
    render();
    QCOMPARE(painted.constLast(), GlassineInk::Content::Motion);
    // it was for that one commit
    canvas->update();
    QTest::qWait(50);
    QCOMPARE(m_ink->content(), GlassineInk::Content::None);
    render();
    QCOMPARE(painted.constLast(), GlassineInk::Content::None);

    auto *pages{m_context->pageManager()};
    pages->insertPage(1, new Page{m_context});
    pages->setCurrentPage(1);
    render();
    QCOMPARE(m_ink->content(), GlassineInk::Content::None);
    pages->setCurrentPage(0);
    painted.clear();
    renderingContext->markForRender();
    renderingContext->markForUpdate();
    QTRY_VERIFY(!painted.isEmpty());
    QCOMPARE(painted.constFirst(), GlassineInk::Content::Page);
    disconnect(renderingContext, &RenderingContext::canvasRendered, this, nullptr);
}

#include "moc_glassineinktest.cpp"
