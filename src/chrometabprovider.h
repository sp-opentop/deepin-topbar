// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#pragma once

#include "chromesessionparser.h"
#include "chromeshortcutplanner.h"

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVector>

class ChromeShortcutInjector;
class X11WindowTracker;

class ChromiumTabProvider final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY tabsChanged FINAL)
    Q_PROPERTY(int windowCount READ windowCount NOTIFY tabsChanged FINAL)
    Q_PROPERTY(int tabCount READ tabCount NOTIFY tabsChanged FINAL)
    Q_PROPERTY(QVariantList windows READ windows NOTIFY tabsChanged FINAL)

public:
    explicit ChromiumTabProvider(X11WindowTracker *windowTracker = nullptr,
                                 QObject *parent = nullptr);

    void start();

    bool available() const { return m_windowCount > 0 && m_tabCount > 0; }
    int windowCount() const { return m_windowCount; }
    int tabCount() const { return m_tabCount; }
    QVariantList windows() const { return m_windows; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE bool activateTab(qulonglong x11WindowId, qulonglong tabId);

Q_SIGNALS:
    void tabsChanged();

private:
    struct X11WindowInfo {
        qulonglong id = 0;
        QString title;
        QString appName;
        QString wmClass;
        QString browserId;
        bool active = false;
    };

    struct SessionWindow {
        QString browserId;
        QString appName;
        quint32 id = 0;
        quint32 selectedTabId = 0;
        int type = 0;
        bool active = false;
        QString title;
        QString matchTitle;
        QStringList matchTitles;
        QVector<ChromeTabInfo> tabs;
    };

    struct SessionFile {
        QString path;
        QString browserId;
        QString appName;
        qint64 size = 0;
        qint64 modifiedMs = 0;
    };

    QVector<X11WindowInfo> readX11Windows() const;
    QVector<SessionFile> discoverSessionFiles(const QSet<QString> &neededBrowsers) const;
    void loadSessionFiles(const QVector<SessionFile> &files);
    void rematchWindows();
    void clearSnapshot();
    void pollPendingTabSwitch();
    void clearPendingTabSwitch();

    X11WindowTracker *m_windowTracker = nullptr;
    ChromeShortcutInjector *m_shortcutInjector = nullptr;
    QTimer m_pollTimer;
    QTimer m_tabSwitchTimer;
    QElapsedTimer m_activationWaitTimer;
    QElapsedTimer m_activationSettleTimer;
    qulonglong m_pendingX11WindowId = 0;
    QVector<ChromeTabKeyStep> m_pendingShortcutPlan;
    bool m_activationRetried = false;
    QVector<SessionWindow> m_sessionWindows;
    QStringList m_lastFileSignature;
    QVariantList m_windows;
    int m_windowCount = 0;
    int m_tabCount = 0;
    bool m_hasSnapshot = false;
};
