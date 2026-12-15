// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#pragma once

#include <QtGlobal>

class QByteArray;
class QString;

class X11ScreenMetrics final
{
public:
    // Returns the current monitor width in X11 device pixels.
    static int physicalWidth(const QByteArray &outputName);

    // Number of logical pixels to add to the QML screen width so the mapped
    // X11 window still reaches the monitor's physical right edge under
    // fractional scaling. Falls back cleanly if XRandR cannot identify output.
    static int logicalOverscan(const QString &outputName,
                               int logicalWidth,
                               qreal dpr);

    static int logicalOverscanForMetrics(int physicalWidth,
                                         int logicalWidth,
                                         qreal dpr);
};
