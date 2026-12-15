// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#pragma once

#include <QByteArray>
#include <QString>
#include <QVector>

QString sanitizeChromeTitle(const QString &value);

struct ChromeTabInfo {
    quint32 id = 0;
    int visualIndex = 0;
    bool pinned = false;
    bool selected = false;
    QString title;
};

struct ChromeWindowInfo {
    quint32 id = 0;
    int type = 0;
    quint32 selectedTabId = 0;
    QString title;
    QVector<ChromeTabInfo> tabs;
};

struct ChromeSessionParseResult {
    bool valid = false;
    bool complete = false;
    quint32 activeWindowId = 0;
    QVector<ChromeWindowInfo> windows;
    int tabCount = 0;
};

// Parses Chromium's plain-text SNSS session format (file version 3).
// Only the data needed to present browser windows and tabs is decoded.
class ChromeSessionParser final
{
public:
    static ChromeSessionParseResult parse(const QByteArray &data);
};
