// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#include "wlwindowtracker.h"
#include "appidentity.h"

#include <QDebug>
#include <QGuiApplication>
#include <QMetaObject>
#include <QtWaylandClient/QWaylandClientExtension>

#include <qpa/qplatformnativeinterface.h>

#include "wayland-wlr-foreign-toplevel-management-unstable-v1-client-protocol.h"
#include "qwayland-wlr-foreign-toplevel-management-unstable-v1.h"

namespace {

// Protocol state values from the generated enum.
constexpr uint32_t kStateActivated = ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_ACTIVATED;
constexpr uint32_t kStateMinimized = ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_MINIMIZED;
constexpr uint32_t kStateMaximized = ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_MAXIMIZED;

} // namespace

// The glue classes below match the forward declarations in the header; they
// must live in the global namespace (an anonymous namespace would make them
// distinct types from WlWindowTracker's friends and members).
// Wraps one foreign-toplevel handle, forwarding the scanner-generated event
// virtuals to the tracker. Not a QObject on purpose: the generated wrapper
// is a plain C++ class, and stacking it under QWaylandClientExtension keeps
// a single QObject per tracker.
class WlToplevel final : public QtWayland::zwlr_foreign_toplevel_handle_v1
{
public:
    explicit WlToplevel(struct ::zwlr_foreign_toplevel_handle_v1 *object)
        : QtWayland::zwlr_foreign_toplevel_handle_v1(object)
    {
    }
    ~WlToplevel() override
    {
        // Protocol cleanup if the tracker goes away before the compositor
        // reported the window closed; destroy() clears the proxy pointer.
        if (isInitialized())
            destroy();
    }

    WlWindowTracker *q = nullptr;

protected:
    void zwlr_foreign_toplevel_handle_v1_title(const QString &title) override
    {
        q->toplevelTitleChanged(this, title);
    }
    void zwlr_foreign_toplevel_handle_v1_app_id(const QString &appId) override
    {
        q->toplevelAppIdChanged(this, appId);
    }
    void zwlr_foreign_toplevel_handle_v1_output_enter(struct ::wl_output *) override { }
    void zwlr_foreign_toplevel_handle_v1_output_leave(struct ::wl_output *) override { }
    void zwlr_foreign_toplevel_handle_v1_state(wl_array *states) override
    {
        q->toplevelStatesChanged(this, states);
    }
    void zwlr_foreign_toplevel_handle_v1_done() override
    {
        q->toplevelDone(this);
    }
    void zwlr_foreign_toplevel_handle_v1_closed() override
    {
        q->toplevelClosed(this);
    }
    void zwlr_foreign_toplevel_handle_v1_parent(struct ::zwlr_foreign_toplevel_handle_v1 *) override { }
};

// Binds zwlr_foreign_toplevel_manager_v1 through QWaylandClientExtension:
// Qt's Wayland integration matches the global on its own registry and calls
// bind() on the GUI thread, dispatching all manager/handle events safely
// alongside the platform reader thread.
class WlForeignToplevelManager final
    : public QWaylandClientExtension
    , public QtWayland::zwlr_foreign_toplevel_manager_v1
{
public:
    explicit WlForeignToplevelManager(WlWindowTracker *tracker)
        : QWaylandClientExtension(3)
        , m_tracker(tracker)
    {
        initialize();
    }

    const wl_interface *extensionInterface() const override
    {
        return QtWayland::zwlr_foreign_toplevel_manager_v1::interface();
    }

    void bind(wl_registry *registry, int id, int version) override
    {
        // NB: bind() runs synchronously inside initialize(), i.e. while the
        // tracker's m_managerExt unique_ptr is still under construction —
        // pass what it needs, never reach back through the tracker.
        const int bound = qMin(version, int(interface()->version));
        init(registry, id, bound);
        m_tracker->managerBound(bound);
    }

protected:
    void zwlr_foreign_toplevel_manager_v1_toplevel(
        struct ::zwlr_foreign_toplevel_handle_v1 *object) override
    {
        m_tracker->addToplevel(object);
    }

    void zwlr_foreign_toplevel_manager_v1_finished() override
    {
        m_tracker->managerFinished();
    }

private:
    WlWindowTracker *m_tracker = nullptr;
};

// wl_seat is needed only to call handle->activate(); bind it through the
// same extension machinery. No listener — capability events can be ignored.
class WlSeatExtension final : public QWaylandClientExtension
{
public:
    WlSeatExtension()
        : QWaylandClientExtension(5)
    {
        initialize();
    }

    const wl_interface *extensionInterface() const override
    {
        return &wl_seat_interface;
    }

    void bind(wl_registry *registry, int id, int version) override
    {
        m_seat = static_cast<wl_seat *>(wl_registry_bind(
            registry, id, &wl_seat_interface, qMin(version, 5)));
    }

    wl_seat *seat() const { return m_seat; }

private:
    wl_seat *m_seat = nullptr;
};

WlWindowTracker::WlWindowTracker(QObject *parent)
    : WindowTracker(parent)
{
}

WlWindowTracker::~WlWindowTracker()
{
    teardown();
}

void WlWindowTracker::start()
{
    if (m_managerExt)
        return;

    // Borrowed display pointer, for wl_display_flush only. Never create
    // proxies on it — anything we make on the default queue is invisible to
    // Qt's dispatch; the extensions below ride Qt's own queues instead.
    if (QPlatformNativeInterface *native = QGuiApplication::platformNativeInterface()) {
        m_display = static_cast<wl_display *>(native->nativeResourceForIntegration(
            QByteArrayLiteral("display")));
    }

    m_seatExt = std::make_unique<WlSeatExtension>();
    m_managerExt = std::make_unique<WlForeignToplevelManager>(this);
}

bool WlWindowTracker::available() const
{
    return m_managerActive;
}

void WlWindowTracker::managerBound(int protocolVersion)
{
    m_managerActive = true;
    qDebug() << "foreign-toplevel manager bound (v" << protocolVersion << ")";
    Q_EMIT availableChanged();
}

void WlWindowTracker::addToplevel(zwlr_foreign_toplevel_handle_v1 *rawHandle)
{
    if (!rawHandle)
        return;
    Toplevel top;
    top.handle = new WlToplevel(rawHandle);
    top.handle->q = this;
    top.id = m_nextId++;
    m_toplevels.append(top);
}

WlWindowTracker::Toplevel *WlWindowTracker::findToplevel(WlToplevel *handle)
{
    for (Toplevel &top : m_toplevels) {
        if (top.handle == handle)
            return &top;
    }
    return nullptr;
}

void WlWindowTracker::toplevelTitleChanged(WlToplevel *handle, const QString &title)
{
    if (Toplevel *top = findToplevel(handle))
        top->title = title;
}

void WlWindowTracker::toplevelAppIdChanged(WlToplevel *handle, const QString &appId)
{
    if (Toplevel *top = findToplevel(handle)) {
        top->appId = appId;
        top->identityResolved = false;
    }
}

void WlWindowTracker::toplevelStatesChanged(WlToplevel *handle, wl_array *states)
{
    Toplevel *top = findToplevel(handle);
    if (!top)
        return;

    top->active = false;
    top->minimized = false;
    top->maximized = false;
    top->demandsAttention = false; // no urgency state in the protocol
    const auto *begin = static_cast<const uint32_t *>(states->data);
    const size_t count = states->size / sizeof(uint32_t);
    for (size_t i = 0; i < count; ++i) {
        switch (begin[i]) {
        case kStateActivated: top->active = true; break;
        case kStateMinimized: top->minimized = true; break;
        case kStateMaximized: top->maximized = true; break;
        case ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_FULLSCREEN: break;
        default: break;
        }
    }
}

void WlWindowTracker::resolveIdentity(Toplevel &top)
{
    if (top.identityResolved || top.appId.isEmpty())
        return;
    const AppIdentity::Identity identity = AppIdentity::resolve(top.appId);
    top.appName = identity.name;
    top.iconData = identity.iconDataUrl;
    top.identityResolved = true;
}

QVariantMap WlWindowTracker::toVariant(const Toplevel &top) const
{
    QVariantMap map;
    map.insert(QStringLiteral("id"), QVariant::fromValue<qulonglong>(top.id));
    map.insert(QStringLiteral("title"), top.title);
    map.insert(QStringLiteral("appName"), top.appName);
    map.insert(QStringLiteral("icon"), top.iconData);
    // Field kept for QML/ChromiumTabProvider compatibility: app_id plays the
    // role of WM_CLASS on Wayland.
    map.insert(QStringLiteral("wmClass"), top.appId);
    map.insert(QStringLiteral("pid"), 0);
    map.insert(QStringLiteral("minimized"), top.minimized);
    map.insert(QStringLiteral("maximized"), top.maximized);
    map.insert(QStringLiteral("active"), top.active);
    map.insert(QStringLiteral("demandsAttention"), top.demandsAttention);
    return map;
}

void WlWindowTracker::toplevelDone(WlToplevel *handle)
{
    Toplevel *top = findToplevel(handle);
    if (!top)
        return;
    resolveIdentity(*top);
    rebuildAndEmit();
}

void WlWindowTracker::toplevelClosed(WlToplevel *handle)
{
    for (int i = 0; i < m_toplevels.size(); ++i) {
        if (m_toplevels.at(i).handle == handle) {
            m_toplevels.removeAt(i);
            break;
        }
    }
    // Protocol cleanup: send the destroy request (clears the wrapper's proxy
    // pointer, so the deferred delete below must not send anything more).
    handle->destroy();
    // The wrapper is not a QObject and we are inside its event virtual;
    // delete it once this callback chain has unwound.
    QMetaObject::invokeMethod(this, [handle]() { delete handle; },
                              Qt::QueuedConnection);
    rebuildAndEmit();
}

void WlWindowTracker::rebuildAndEmit()
{
    QVariantList windows;
    windows.reserve(m_toplevels.size());
    qulonglong activeId = 0;
    QVariantMap activeWindow;
    for (const Toplevel &top : std::as_const(m_toplevels)) {
        if (top.active && !top.minimized && activeId == 0) {
            activeId = top.id;
            activeWindow = toVariant(top);
        }
        windows.append(toVariant(top));
    }
    // Fall back to any window flagged active (e.g. minimized-active combos).
    if (activeId == 0) {
        for (const Toplevel &top : std::as_const(m_toplevels)) {
            if (top.active) {
                activeId = top.id;
                activeWindow = toVariant(top);
                break;
            }
        }
    }

    const bool activeChanged = activeId != m_activeId;
    m_activeId = activeId;
    m_activeWindow = activeWindow;
    m_windows = windows;
    qDebug() << "WlWindowTracker: windows=" << m_toplevels.size()
             << "activeId=" << m_activeId;
    Q_EMIT windowsChanged();
    if (activeChanged)
        Q_EMIT activeWindowChanged();
}

void WlWindowTracker::refresh()
{
    // The protocol is push-based; re-emit current state.
    rebuildAndEmit();
}

WlWindowTracker::Toplevel *WlWindowTracker::findById(qulonglong id)
{
    for (Toplevel &top : m_toplevels) {
        if (top.id == id)
            return &top;
    }
    return nullptr;
}

void WlWindowTracker::flushRequests()
{
    if (m_display)
        wl_display_flush(m_display);
}

bool WlWindowTracker::activateWindow(qulonglong windowId)
{
    Toplevel *top = findById(windowId);
    if (!top || !m_seatExt || !m_seatExt->seat())
        return false;
    top->handle->activate(m_seatExt->seat());
    flushRequests();
    return true;
}

bool WlWindowTracker::minimizeWindow(qulonglong windowId)
{
    Toplevel *top = findById(windowId);
    if (!top)
        return false;
    top->handle->set_minimized();
    flushRequests();
    return true;
}

bool WlWindowTracker::toggleMaximizeWindow(qulonglong windowId)
{
    Toplevel *top = findById(windowId);
    if (!top)
        return false;
    if (top->maximized)
        top->handle->unset_maximized();
    else
        top->handle->set_maximized();
    flushRequests();
    return true;
}

bool WlWindowTracker::closeWindow(qulonglong windowId)
{
    Toplevel *top = findById(windowId);
    if (!top)
        return false;
    top->handle->close();
    flushRequests();
    return true;
}

bool WlWindowTracker::setWindowBlur(QObject *, bool, int)
{
    // Per-window blur behind client surfaces is a KWin/X11 effect; Treeland
    // applies its own glass styling system-side.
    return true;
}

void WlWindowTracker::activateActiveWindow()
{
    if (m_activeId != 0)
        activateWindow(m_activeId);
}

void WlWindowTracker::minimizeActiveWindow()
{
    if (m_activeId != 0)
        minimizeWindow(m_activeId);
}

void WlWindowTracker::toggleMaximizeActiveWindow()
{
    if (m_activeId != 0)
        toggleMaximizeWindow(m_activeId);
}

void WlWindowTracker::closeActiveWindow()
{
    if (m_activeId != 0)
        closeWindow(m_activeId);
}

void WlWindowTracker::managerFinished()
{
    qDebug() << "compositor finished the foreign-toplevel manager";
    if (m_managerActive) {
        m_managerActive = false;
        Q_EMIT availableChanged();
    }
    if (!m_toplevels.isEmpty()) {
        m_toplevels.clear();
        rebuildAndEmit();
    }
}

void WlWindowTracker::teardown()
{
    // Deleting a wrapper sends the protocol destroy request if it is still
    // initialized (see ~WlToplevel).
    for (const Toplevel &top : std::as_const(m_toplevels))
        delete top.handle;
    m_toplevels.clear();

    if (m_managerExt && m_managerExt->isInitialized()) {
        m_managerExt->stop();
        // The generated wrapper's destructor does not release the proxy.
        wl_proxy_destroy(reinterpret_cast<wl_proxy *>(m_managerExt->object()));
    }
    m_managerExt.reset();
    m_seatExt.reset();
    m_display = nullptr;
}
