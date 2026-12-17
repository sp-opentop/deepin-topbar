// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#pragma once

#include <QString>

class SystemActions final
{
public:
    static bool lockScreen(QString *error = nullptr);
    static bool logout(QString *error = nullptr);
    static bool powerOff(QString *error = nullptr);
    static bool reboot(QString *error = nullptr);
    static bool suspend(QString *error = nullptr);
    static bool toggleLauncher(QString *error = nullptr);
    static bool perform(const QString &action, QString *error = nullptr);
    static QString currentUserDisplayName();
};
