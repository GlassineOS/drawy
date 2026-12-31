// SPDX-FileCopyrightText: 2026 GlassineOS contributors
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "glassineink.hpp"

#include <QEvent>
#include <QGuiApplication>
#include <QWidget>
#include <QWindow>
#include <private/qhighdpiscaling_p.h>
#include <qguiapplication_platform.h>
#include <qpa/qplatformwindow_p.h>

#include <algorithm>
#include <cstring>
#include <sys/mman.h>
#include <unistd.h>
#include <utility>
#include <wayland-client.h>

#include "canvas/canvas.hpp"
#include "components/toolbar.hpp"
#include "context/applicationcontext.hpp"
#include "context/renderingcontext.hpp"
#include "context/spatialcontext.hpp"
#include "context/uicontext.hpp"
#include "controller/controller.hpp"
#include "drawy_debug.h"
#include "drawyglobalconfig.h"
#include "item/itemutils.hpp"
#include "page/pagemanager.hpp"
#include "properties/widgets/propertymanager.hpp"
#include "wayland-glassine-ink-v1-client-protocol.h"

using WaylandWindow = QNativeInterface::Private::QWaylandWindow;

namespace
{
constexpr uint32_t minVersion{3}; // brush objects
constexpr uint32_t maxVersion{5};

// room around the bars, so that a stroke's width doesn't reach under them
constexpr int barMargin{4};

WaylandWindow *waylandWindow(const QWidget *widget)
{
    QWindow *window{widget->windowHandle()};
    return window ? window->nativeInterface<WaylandWindow>() : nullptr;
}

// the compositor maps and copies it at once
int maskFile(const QByteArray &mask)
{
    const int fd{memfd_create("drawy-ink-tip", MFD_CLOEXEC)};
    if (fd >= 0 && write(fd, mask.constData(), mask.size()) != mask.size()) {
        close(fd);
        return -1;
    }
    return fd;
}
} // namespace

struct GlassineInk::Connection {
    wl_display *display{nullptr};
    wl_compositor *compositor{nullptr};
    wl_event_queue *queue{nullptr}; // ours: Qt never dispatches these objects
    glassine_ink_manager_v1 *manager{nullptr};
    uint32_t version{0};

    static std::unique_ptr<Connection> open()
    {
        auto *application{qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>()};
        if (!application || !application->display()) {
            return nullptr;
        }

        auto connection{std::make_unique<Connection>()};
        connection->display = application->display();
        connection->compositor = application->compositor();
        connection->queue = wl_display_create_queue(connection->display);

        auto *display{static_cast<wl_display *>(wl_proxy_create_wrapper(connection->display))};
        wl_proxy_set_queue(reinterpret_cast<wl_proxy *>(display), connection->queue);
        wl_registry *registry{wl_display_get_registry(display)};
        wl_proxy_wrapper_destroy(display);

        static constexpr wl_registry_listener listener{
            .global =
                [](void *data, wl_registry *registry, uint32_t name, const char *interface, uint32_t version) {
                    auto *self{static_cast<Connection *>(data)};
                    if (std::strcmp(interface, glassine_ink_manager_v1_interface.name) == 0 && version >= minVersion && !self->manager) {
                        self->version = std::min(version, maxVersion);
                        self->manager = static_cast<glassine_ink_manager_v1 *>(
                            wl_registry_bind(registry, name, &glassine_ink_manager_v1_interface, self->version));
                    }
                },
            .global_remove = [](void *, wl_registry *, uint32_t) {},
        };
        wl_registry_add_listener(registry, &listener, connection.get());
        wl_display_roundtrip_queue(connection->display, connection->queue);
        wl_registry_destroy(registry);

        if (!connection->manager || !connection->compositor) {
            return nullptr;
        }
        qCDebug(DRAWY_LOG) << "glassine_ink_v1, version" << connection->version;
        return connection;
    }

    Connection() = default;
    Q_DISABLE_COPY_MOVE(Connection)
    ~Connection()
    {
        // at the application's end Qt may have closed the display already
        if (!qGuiApp || !qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>()) {
            return;
        }
        if (manager) {
            glassine_ink_manager_v1_destroy(manager);
        }
        if (queue) {
            wl_event_queue_destroy(queue);
        }
    }
};

struct GlassineInk::Surface {
    struct End {
        std::optional<Ink::Brush> sent;
        glassine_ink_brush_v1 *object{nullptr};
    };

    const Connection &connection;
    wl_surface *surface;
    glassine_ink_surface_v1 *ink;
    std::optional<QRegion> area;
    std::array<End, 2> ends;

    Surface(const Connection &connection, wl_surface *surface)
        : connection{connection}
        , surface{surface}
        , ink{glassine_ink_manager_v1_get_ink_surface(connection.manager, surface)}
    {
    }
    Q_DISABLE_COPY_MOVE(Surface)
    ~Surface()
    {
        glassine_ink_surface_v1_destroy(ink);
        for (const End &end : ends) {
            if (end.object) {
                glassine_ink_brush_v1_destroy(end.object);
            }
        }
    }

    bool setArea(const QRegion &newArea)
    {
        if (area == newArea) {
            return false;
        }
        area = newArea;

        wl_region *region{wl_compositor_create_region(connection.compositor)};
        for (const QRect &rect : newArea) {
            wl_region_add(region, rect.x(), rect.y(), rect.width(), rect.height());
        }
        glassine_ink_surface_v1_set_areas(ink, region);
        wl_region_destroy(region);
        return true;
    }

    bool setBrush(const PenEnd penEnd, const Ink::Brush &brush)
    {
        End &end{ends[static_cast<size_t>(penEnd)]};
        if (end.sent == brush) {
            return false;
        }
        const auto tool{static_cast<uint32_t>(penEnd)};

        if (brush.shape == Ink::Brush::Shape::None) {
            glassine_ink_surface_v1_set_brush(ink, tool, GLASSINE_INK_SURFACE_V1_KIND_NONE, 0, 0, wl_fixed_from_int(1));
            end.sent = brush;
            return true;
        }

        // the compositor keeps an old brush until another one is selected
        glassine_ink_brush_v1 *old{nullptr};
        if (!end.object || !end.sent || !end.sent->sameLook(brush)) {
            old = std::exchange(end.object, createBrush(brush));
        }
        glassine_ink_surface_v1_set_brush_object(ink,
                                                 tool,
                                                 end.object,
                                                 wl_fixed_from_double(brush.minDiameter),
                                                 wl_fixed_from_double(brush.maxDiameter));
        if (old) {
            glassine_ink_brush_v1_destroy(old);
        }
        end.sent = brush;
        return true;
    }

    [[nodiscard]] glassine_ink_brush_v1 *createBrush(const Ink::Brush &brush) const
    {
        glassine_ink_brush_v1 *object{glassine_ink_manager_v1_create_brush(connection.manager)};
        const QByteArray mask{Ink::dabMask(brush.shape)};
        glassine_ink_brush_v1_set_shape(object,
                                        wl_fixed_from_int(1),
                                        wl_fixed_from_double(Ink::dabSpacing(brush.shape)),
                                        wl_fixed_from_int(1),
                                        0,
                                        mask.isEmpty() ? GLASSINE_INK_BRUSH_V1_ANGLE_MODE_FIXED : GLASSINE_INK_BRUSH_V1_ANGLE_MODE_DIRECTION);
        if (!mask.isEmpty()) {
            const int fd{maskFile(mask)};
            if (fd >= 0) {
                glassine_ink_brush_v1_set_tip(object, fd, Ink::tipSize, 1);
                close(fd);
            } else {
                // without its mask a dash would be a big disc
                glassine_ink_brush_v1_set_ink(object, GLASSINE_INK_BRUSH_V1_INK_KIND_NONE, 0, 0, 0);
                return object;
            }
        }
        glassine_ink_brush_v1_set_ink(object, GLASSINE_INK_BRUSH_V1_INK_KIND_INK, brush.grey, 255, static_cast<uint32_t>(brush.blend));
        return object;
    }
};

GlassineInk::GlassineInk(ApplicationContext *context, Controller *controller, QWidget *window)
    : QObject{window}
    , m_context{context}
    , m_controller{controller}
    , m_window{window}
    , m_connection{Connection::open()}
{
    const auto *renderingContext{context->renderingContext()};
    const auto *uiContext{context->uiContext()};
    const Canvas *canvas{renderingContext->canvas()};

    m_updateTimer.setSingleShot(true);
    m_updateTimer.setInterval(0);
    connect(&m_updateTimer, &QTimer::timeout, this, &GlassineInk::update);

    connect(uiContext->toolBar(), &ToolBar::toolChanged, this, &GlassineInk::updateSoon);
    connect(uiContext->propertyManager(), &PropertyManager::propertyUpdated, this, &GlassineInk::updateSoon);
    connect(uiContext, &UIContext::themeChanged, this, &GlassineInk::updateSoon);
    connect(renderingContext, &RenderingContext::zoomFactorChanged, this, &GlassineInk::updateSoon);
    connect(canvas, &Canvas::resizeEventCalled, this, &GlassineInk::updateSoon);
    // A pen hovers before it draws: whatever the signals above missed is sent then. The
    // controller has switched to the tool of the pen's other end by now.
    connect(canvas, &Canvas::tablet, this, &GlassineInk::update);

    connect(renderingContext, &RenderingContext::canvasRendered, this, &GlassineInk::canvasRendered);
    connect(canvas, &Canvas::painting, this, &GlassineInk::canvasPainting);

    // the bars over the canvas come, go and grow
    m_window->installEventFilter(this);
    const auto children{m_window->findChildren<QWidget *>(Qt::FindDirectChildrenOnly)};
    for (QWidget *child : children) {
        child->installEventFilter(this);
    }
    updateSoon();
}

GlassineInk::~GlassineInk() = default;

QRegion GlassineInk::area() const
{
    const Canvas *canvas{m_context->renderingContext()->canvas()};
    if (!canvas->isVisible()) {
        return {};
    }

    QRegion region{QRect{canvas->mapTo(m_window, QPoint{0, 0}), canvas->size()} & m_window->rect()};
    const auto children{m_window->findChildren<QWidget *>(Qt::FindDirectChildrenOnly)};
    for (const QWidget *child : children) {
        if (child != canvas && !child->isWindow() && child->isVisible()) {
            region -= child->geometry().adjusted(-barMargin, -barMargin, barMargin, barMargin);
        }
    }
    return region;
}

Ink::Brush GlassineInk::brush(const PenEnd end) const
{
    // The eraser removes whole items when the pen lifts, a shape changes until then, the
    // other tools draw nothing: Drawy's own frames have to show those.
    if (m_controller->toolOfPen(end == PenEnd::Eraser) != Tool::Type::Freeform) {
        return {};
    }

    const auto *renderingContext{m_context->renderingContext()};
    const auto *properties{m_context->uiContext()->propertyManager()};
    const Canvas *canvas{renderingContext->canvas()};

    const qreal thickness{properties->value(Property::Type::StrokeWidth).value<qreal>() * renderingContext->zoomFactor() / canvas->scale()};
    QColor color{properties->value(Property::Type::StrokeColor).value<QColor>()};
    color.setAlpha(properties->value(Property::Type::Opacity).value<int>());
    const Qt::PenStyle style{ItemUtils::convertItemStrokeTypeStringToPenStyle(properties->value(Property::Type::StrokeStyle).value<QString>())};

    return Ink::penBrush(thickness, color, canvas->canvasBg(), style, DrawyGlobalConfig::self()->thinning());
}

GlassineInk::Content GlassineInk::content() const
{
    return m_content;
}

bool GlassineInk::eventFilter(QObject *watched, QEvent *event)
{
    switch (event->type()) {
    case QEvent::ChildAdded:
        if (auto *child{static_cast<QChildEvent *>(event)->child()}; watched == m_window && child->isWidgetType()) {
            child->installEventFilter(this);
        }
        updateSoon();
        break;
    case QEvent::ChildRemoved:
    case QEvent::Show:
    case QEvent::Hide:
    case QEvent::Move:
    case QEvent::Resize:
        updateSoon();
        break;
    default:
        break;
    }
    return QObject::eventFilter(watched, event);
}

void GlassineInk::updateSoon()
{
    if (m_connection && !m_updateTimer.isActive()) {
        m_updateTimer.start();
    }
}

bool GlassineInk::ensureSurface()
{
    if (!m_connection) {
        return false;
    }

    WaylandWindow *window{waylandWindow(m_window)};
    wl_surface *surface{window ? window->surface() : nullptr};
    if (m_surface && m_surface->surface != surface) {
        m_surface.reset();
    }
    if (!surface) {
        return false;
    }

    if (!m_surface) {
        // a window that is hidden and shown again gets another surface, maybe at the same address
        connect(window, &WaylandWindow::surfaceDestroyed, this, &GlassineInk::surfaceDestroyed, Qt::UniqueConnection);
        connect(window, &WaylandWindow::surfaceCreated, this, &GlassineInk::updateSoon, Qt::UniqueConnection);
        m_surface = std::make_unique<Surface>(*m_connection, surface);
    }
    return true;
}

void GlassineInk::surfaceDestroyed()
{
    m_surface.reset();
}

void GlassineInk::update()
{
    if (!ensureSurface()) {
        return;
    }

    // the surface's coordinates: with a frame that Qt draws, and Qt's own scale factor
    const QWindow *window{m_window->windowHandle()};
    const qreal factor{QHighDpiScaling::factor(window)};
    const QMargins frame{window->frameMargins()};
    QRegion surfaceArea;
    for (const QRect &rect : area().translated(frame.left(), frame.top())) {
        surfaceArea += QRectF{rect.x() * factor, rect.y() * factor, rect.width() * factor, rect.height() * factor}.toRect();
    }

    bool sent{m_surface->setArea(surfaceArea)};
    for (const PenEnd end : {PenEnd::Tip, PenEnd::Eraser}) {
        Ink::Brush endBrush{brush(end)};
        endBrush.minDiameter *= factor;
        endBrush.maxDiameter *= factor;
        sent |= m_surface->setBrush(end, endBrush);
    }

    if (sent) {
        wl_display_flush(m_connection->display);
    }
}

void GlassineInk::canvasRendered()
{
    const View view{m_context->pageManager()->currentPageObject(), m_context->spatialContext()->offsetPos(), m_context->renderingContext()->zoomFactor()};

    if (m_view && (m_view->page != view.page || m_view->zoom != view.zoom)) {
        m_content = Content::Page;
    } else if (m_view && m_view->offsetPos != view.offsetPos) {
        m_content = Content::Motion;
    } else if (!m_view) {
        m_content = Content::None;
    }
    // else: rendered again before it was painted, it still is what it was
    m_view = view;
}

void GlassineInk::canvasPainting()
{
    // Qt commits the surface right after its widgets have painted
    const Content content{std::exchange(m_content, Content::None)};
    if (content != Content::None && m_connection && m_connection->version >= GLASSINE_INK_SURFACE_V1_SET_CONTENT_SINCE_VERSION && ensureSurface()) {
        glassine_ink_surface_v1_set_content(m_surface->ink, static_cast<uint32_t>(content));
    }
}

#include "moc_glassineink.cpp"
