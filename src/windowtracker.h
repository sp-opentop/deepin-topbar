// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#pragma once

#include <QObject>
#include <QVariantList>
#include <QVariantMap>

// Platform-neutral window tracking interface shared by the X11 (EWMH) and
// Wayland (wlr foreign-toplevel) backends. The field names of the exported
// QVariantMap/QVariantList values (id, title, appName, icon, wmClass, pid,
// minimized, maximized, active, demandsAttention) are consumed by
// package/TopbarWindow.qml and ChromiumTabProvider and must stay identical
// across backends.
class WindowTracker : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY availableChanged FINAL)
    Q_PROPERTY(QVariantMap activeWindow READ activeWindow NOTIFY activeWindowChanged FINAL)
    Q_PROPERTY(QVariantList windows READ windows NOTIFY windowsChanged FINAL)

public:
    explicit WindowTracker(QObject *parent = nullptr)
        : QObject(parent)
    {
    }
    ~WindowTracker() override = default;

    virtual void start() = 0;

    virtual bool available() const = 0;
    virtual QVariantMap activeWindow() const = 0;
    virtual QVariantList windows() const = 0;
    virtual qulonglong currentActiveWindowId() const = 0;

    Q_INVOKABLE virtual void refresh() = 0;
    Q_INVOKABLE virtual bool activateWindow(qulonglong windowId) = 0;
    Q_INVOKABLE virtual bool minimizeWindow(qulonglong windowId) = 0;
    Q_INVOKABLE virtual bool toggleMaximizeWindow(qulonglong windowId) = 0;
    Q_INVOKABLE virtual bool closeWindow(qulonglong windowId) = 0;
    Q_INVOKABLE virtual bool setWindowBlur(QObject *window, bool enabled, int radius = 0) = 0;

    Q_INVOKABLE virtual void activateActiveWindow() = 0;
    Q_INVOKABLE virtual void minimizeActiveWindow() = 0;
    Q_INVOKABLE virtual void toggleMaximizeActiveWindow() = 0;
    Q_INVOKABLE virtual void closeActiveWindow() = 0;

Q_SIGNALS:
    void availableChanged();
    void activeWindowChanged();
    void windowsChanged();
};
