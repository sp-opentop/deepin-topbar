// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#pragma once

#include <QVector>

struct ChromeTabKeyStep {
    enum Kind {
        Digit,
        NextTab,
        PreviousTab,
    };

    Kind kind = Digit;
    int digit = 0;
};

inline QVector<ChromeTabKeyStep> planChromeTabSwitch(int tabIndex, int tabCount)
{
    QVector<ChromeTabKeyStep> plan;
    if (tabCount <= 0 || tabIndex < 0 || tabIndex >= tabCount)
        return plan;

    // Chrome reserves Ctrl+1..Ctrl+8 for the first eight tabs and Ctrl+9 for
    // the final tab. Other positions are reached from whichever end is nearer
    // with Ctrl+Page Down / Ctrl+Page Up, which follow tab-strip order (unlike
    // the most-recently-used Ctrl+Tab / Ctrl+Shift+Tab shortcuts).
    if (tabIndex <= 7) {
        plan.append({ChromeTabKeyStep::Digit, tabIndex + 1});
        return plan;
    }
    if (tabIndex == tabCount - 1) {
        plan.append({ChromeTabKeyStep::Digit, 9});
        return plan;
    }

    const int stepsFromFirst = tabIndex;
    const int stepsFromLast = tabCount - 1 - tabIndex;
    if (stepsFromFirst <= stepsFromLast) {
        plan.append({ChromeTabKeyStep::Digit, 1});
        plan.reserve(1 + stepsFromFirst);
        for (int i = 0; i < stepsFromFirst; ++i)
            plan.append({ChromeTabKeyStep::NextTab, 0});
    } else {
        plan.append({ChromeTabKeyStep::Digit, 9});
        plan.reserve(1 + stepsFromLast);
        for (int i = 0; i < stepsFromLast; ++i)
            plan.append({ChromeTabKeyStep::PreviousTab, 0});
    }
    return plan;
}
