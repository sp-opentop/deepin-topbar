// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#include "x11screenmetrics.h"

#include <QCoreApplication>
#include <QDebug>

namespace {

int failures = 0;

void expectOverscan(int physicalWidth, int logicalWidth, qreal dpr, int expected)
{
    const int actual = X11ScreenMetrics::logicalOverscanForMetrics(
        physicalWidth, logicalWidth, dpr);
    if (actual == expected)
        return;

    ++failures;
    qCritical() << "FAIL width" << physicalWidth << "logical" << logicalWidth
                << "dpr" << dpr << "expected" << expected << "actual" << actual;
}

void testCommonDisplays()
{
    struct Case {
        int physicalWidth;
        int logicalWidth;
        qreal dpr;
        int expectedOverscan;
    };

    const Case cases[] = {
        // Exact scaling should never intrude beyond the monitor.
        {1920, 1920, 1.0, 0},
        {2560, 2560, 1.0, 0},
        {3840, 3840, 1.0, 0},
        {1920, 1536, 1.25, 0},
        {2560, 2048, 1.25, 0},
        {3840, 2560, 1.5, 0},
        {3840, 2194, 1.75, 0},
        // Non-4K panels with rounded logical widths.
        {1366, 1093, 1.25, 0},
        {1366, 1092, 1.25, 1},
        {1600, 1280, 1.25, 0},
        {1440, 1440, 1.0, 0},
        {1920, 1097, 1.75, 0},
        {2880, 1646, 1.75, 0},
        {2880, 1645, 1.75, 1},
        {3200, 2133, 1.5, 0},
        {3200, 2132, 1.5, 1},
        {3072, 1755, 1.75, 1},
    };

    for (const Case &item : cases) {
        expectOverscan(item.physicalWidth, item.logicalWidth, item.dpr,
                       item.expectedOverscan);
    }
}

void testInvalidMetrics()
{
    expectOverscan(0, 1920, 1.0, 0);
    expectOverscan(1920, 0, 1.0, 0);
    expectOverscan(1920, 1920, 0.0, 0);
}

} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    testCommonDisplays();
    testInvalidMetrics();

    if (failures == 0)
        qInfo() << "All X11 screen metric checks passed";
    return failures == 0 ? 0 : 1;
}
