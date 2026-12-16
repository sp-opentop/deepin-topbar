// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#pragma once

#include "windowtracker.h"

#include <QList>
#include <QVariantList>
#include <QVariantMap>
#include <memory>

struct wl_array;
struct wl_display;
struct wl_seat;
struct zwlr_foreign_toplevel_handle_v1;

// Defined in the .cpp on top of the qtwaylandscanner-generated wrappers and
// QWaylandClientExtension. The extension classes hook into Qt's own Wayland
// registry/event machinery — no manual wl_display, wl_registry or event
// queues here (a hand-rolled registry never sees globals because Qt's
// integration only dispatches the queues it created itself).
class WlToplevel;
class WlForeignToplevelManager;
class WlSeatExtension;

// Wayland backend: tracks top-level windows through
// zwlr_foreign_toplevel_management_v1 (implemented by Treeland). Protocol
// events arrive on the GUI thread via Qt's Wayland integration dispatch.
class WlWindowTracker final : public WindowTracker
{
    Q_OBJECT

public:
    explicit WlWindowTracker(QObject *parent = nullptr);
    ~WlWindowTracker() override;

    void start() override;

    bool available() const override;
    QVariantMap activeWindow() const override { return m_activeWindow; }
    QVariantList windows() const override { return m_windows; }
    qulonglong currentActiveWindowId() const override { return m_activeId; }

    void refresh() override;
    bool activateWindow(qulonglong windowId) override;
    bool minimizeWindow(qulonglong windowId) override;
    bool toggleMaximizeWindow(qulonglong windowId) override;
    bool closeWindow(qulonglong windowId) override;
    bool setWindowBlur(QObject *window, bool enabled, int radius = 0) override;

    void activateActiveWindow() override;
    void minimizeActiveWindow() override;
    void toggleMaximizeActiveWindow() override;
    void closeActiveWindow() override;

private:
    friend class WlForeignToplevelManager;
    friend class WlToplevel;

    struct Toplevel
    {
        WlToplevel *handle = nullptr;
        qulonglong id = 0;
        QString title;
        QString appId;
        QString appName;
        QString iconData;
        bool active = false;
        bool minimized = false;
        bool maximized = false;
        bool demandsAttention = false;
        bool identityResolved = false;
    };

    // Callbacks from the glue classes in the .cpp.
    void managerBound(int protocolVersion);
    void managerFinished();
    void addToplevel(zwlr_foreign_toplevel_handle_v1 *rawHandle);
    void toplevelTitleChanged(WlToplevel *handle, const QString &title);
    void toplevelAppIdChanged(WlToplevel *handle, const QString &appId);
    void toplevelStatesChanged(WlToplevel *handle, wl_array *states);
    void toplevelDone(WlToplevel *handle);
    void toplevelClosed(WlToplevel *handle);

    void teardown();
    Toplevel *findToplevel(WlToplevel *handle);

    void resolveIdentity(Toplevel &toplevel);
    QVariantMap toVariant(const Toplevel &toplevel) const;
    void rebuildAndEmit();
    Toplevel *findById(qulonglong id);
    void flushRequests();

    // Insertion-ordered storage; window counts are small so a linear scan
    // per protocol event is fine and keeps list order stable for the QML.
    QList<Toplevel> m_toplevels;

    std::unique_ptr<WlForeignToplevelManager> m_managerExt;
    std::unique_ptr<WlSeatExtension> m_seatExt;
    bool m_managerActive = false;

    // Borrowed from the Qt platform integration; used only to flush
    // marshaled requests after user actions.
    wl_display *m_display = nullptr;

    qulonglong m_nextId = 1;
    QVariantList m_windows;
    QVariantMap m_activeWindow;
    qulonglong m_activeId = 0;
};
