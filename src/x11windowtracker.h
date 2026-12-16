// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#pragma once

#include <QAbstractNativeEventFilter>
#include <QHash>
#include <QImage>
#include <QObject>
#include <QSet>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

#include <array>
#include <optional>

#include <xcb/xcb.h>

class X11WindowTracker final : public QObject, public QAbstractNativeEventFilter
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY availableChanged FINAL)
    Q_PROPERTY(QVariantMap activeWindow READ activeWindow NOTIFY activeWindowChanged FINAL)
    Q_PROPERTY(QVariantList windows READ windows NOTIFY windowsChanged FINAL)

public:
    explicit X11WindowTracker(QObject *parent = nullptr);
    ~X11WindowTracker() override;

    void start();

    bool available() const { return m_connection != nullptr; }
    QVariantMap activeWindow() const { return m_activeWindow; }
    QVariantList windows() const { return m_windows; }
    qulonglong currentActiveWindowId() const;

    Q_INVOKABLE void refresh();
    Q_INVOKABLE bool activateWindow(qulonglong windowId);
    Q_INVOKABLE bool minimizeWindow(qulonglong windowId);
    Q_INVOKABLE bool toggleMaximizeWindow(qulonglong windowId);
    Q_INVOKABLE bool closeWindow(qulonglong windowId);
    Q_INVOKABLE bool setWindowBlur(QObject *window, bool enabled, int radius = 0);

    Q_INVOKABLE void activateActiveWindow();
    Q_INVOKABLE void minimizeActiveWindow();
    Q_INVOKABLE void toggleMaximizeActiveWindow();
    Q_INVOKABLE void closeActiveWindow();

    bool nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result) override;

Q_SIGNALS:
    void availableChanged();
    void activeWindowChanged();
    void windowsChanged();

private:
    struct DesktopApp {
        QString name;
        QString icon;
        QString desktopId;
        QString startupWmClass;
        QString execBase;
    };

    struct WindowInfo {
        xcb_window_t id = XCB_WINDOW_NONE;
        QString title;
        QString appName;
        QString iconData;
        QString wmClass;
        QString wmInstance;
        int pid = 0;
        bool minimized = false;
        bool maximized = false;
        bool active = false;
        bool demandsAttention = false;
    };

    void initializeX11();
    xcb_atom_t atom(const char *name);
    QString propertyText(xcb_window_t window, xcb_atom_t property) const;
    QByteArray propertyBytes(xcb_window_t window, xcb_atom_t property) const;
    uint32_t propertyUint32(xcb_window_t window, xcb_atom_t property) const;
    QVector<xcb_atom_t> propertyAtoms(xcb_window_t window, xcb_atom_t property) const;
    QVector<xcb_window_t> windowList() const;
    xcb_window_t activeWindowId() const;
    int windowPid(xcb_window_t window) const;
    QImage windowIcon(xcb_window_t window) const;
    QImage imageFromCardinalProperty(xcb_window_t window, xcb_atom_t property) const;

    void loadDesktopEntries() const;
    const DesktopApp *resolveDesktopApp(const QString &wmClass, const QString &wmInstance,
                                        int pid, QString *displayName, QString *iconName) const;
    QString iconDataForWindow(xcb_window_t window, const QString &wmClass, const QString &iconName,
                              const QString &appName);
    QString iconDataForTheme(const QString &iconName);
    QString imageToDataUrl(const QImage &image) const;
    static QString friendlyAppName(const QString &wmClass, const QString &wmInstance);
    bool isSkippedWindow(xcb_window_t window, const QString &wmClass, const QString &wmInstance,
                         int pid) const;
    std::optional<WindowInfo> readWindow(xcb_window_t window, xcb_window_t activeId);
    QVariantMap windowToVariant(const WindowInfo &info) const;
    bool windowStillListed(xcb_window_t window) const;

    bool sendClientMessage(xcb_window_t window, xcb_atom_t type,
                           const std::array<uint32_t, 5> &data) const;
    void scheduleRefresh();
    void markDirty(xcb_window_t window);

    xcb_connection_t *m_connection = nullptr;
    xcb_window_t m_root = XCB_WINDOW_NONE;
    bool m_ownedConnection = false;
    bool m_filterInstalled = false;

    xcb_atom_t m_atomActiveWindow = XCB_ATOM_NONE;
    xcb_atom_t m_atomClientList = XCB_ATOM_NONE;
    xcb_atom_t m_atomClientListStacking = XCB_ATOM_NONE;
    xcb_atom_t m_atomWmName = XCB_ATOM_NONE;
    xcb_atom_t m_atomWmClass = XCB_ATOM_NONE;
    xcb_atom_t m_atomWmPid = XCB_ATOM_NONE;
    xcb_atom_t m_atomWmState = XCB_ATOM_NONE;
    xcb_atom_t m_atomWmIcon = XCB_ATOM_NONE;
    xcb_atom_t m_atomWmWindowType = XCB_ATOM_NONE;
    xcb_atom_t m_atomUtf8String = XCB_ATOM_NONE;
    xcb_atom_t m_atomCloseWindow = XCB_ATOM_NONE;
    xcb_atom_t m_atomWmChangeState = XCB_ATOM_NONE;
    xcb_atom_t m_atomMaximizedVert = XCB_ATOM_NONE;
    xcb_atom_t m_atomMaximizedHorz = XCB_ATOM_NONE;
    xcb_atom_t m_atomHidden = XCB_ATOM_NONE;
    xcb_atom_t m_atomDemandsAttention = XCB_ATOM_NONE;
    xcb_atom_t m_atomSkipTaskbar = XCB_ATOM_NONE;
    xcb_atom_t m_atomSkipPager = XCB_ATOM_NONE;
    xcb_atom_t m_atomBlurBehindRegion = XCB_ATOM_NONE;

    QSet<xcb_atom_t> m_skippedTypes;
    QHash<QByteArray, xcb_atom_t> m_atoms;
    mutable QHash<QString, QString> m_iconCache;
    mutable QVector<DesktopApp> m_desktopEntries;
    mutable bool m_desktopEntriesLoaded = false;

    QHash<xcb_window_t, WindowInfo> m_windowCache;
    QSet<xcb_window_t> m_ignoredWindows;
    QSet<xcb_window_t> m_dirtyWindows;
    bool m_allDirty = true;
    bool m_refreshing = false;
    bool m_refreshQueued = false;

    QVariantMap m_activeWindow;
    QVariantList m_windows;
    xcb_window_t m_activeWindowId = XCB_WINDOW_NONE;
    QTimer m_refreshTimer;
    QTimer m_pollTimer;
    int m_pollCount = 0;
};
