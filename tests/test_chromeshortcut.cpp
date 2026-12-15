// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#include "chromeshortcutplanner.h"

#include <QCoreApplication>
#include <QDebug>

namespace {

int failures = 0;

void expectPlan(int tabIndex, int tabCount,
                const QVector<ChromeTabKeyStep> &expected, const QString &label)
{
    const QVector<ChromeTabKeyStep> actual = planChromeTabSwitch(tabIndex, tabCount);
    if (actual.size() != expected.size()) {
        ++failures;
        qCritical().noquote() << "FAIL" << label << "size expected" << expected.size()
                              << "actual" << actual.size();
        return;
    }
    for (int i = 0; i < actual.size(); ++i) {
        if (actual.at(i).kind == expected.at(i).kind
            && actual.at(i).digit == expected.at(i).digit) {
            continue;
        }
        ++failures;
        qCritical().noquote() << "FAIL" << label << "step" << i;
        return;
    }
}

void testDirectDigits()
{
    expectPlan(0, 24, {{ChromeTabKeyStep::Digit, 1}}, QStringLiteral("first tab"));
    expectPlan(7, 24, {{ChromeTabKeyStep::Digit, 8}}, QStringLiteral("eighth tab"));
    expectPlan(23, 24, {{ChromeTabKeyStep::Digit, 9}}, QStringLiteral("last tab"));
    expectPlan(8, 9, {{ChromeTabKeyStep::Digit, 9}}, QStringLiteral("ninth and last tab"));
}

void testNearestEndNavigation()
{
    QVector<ChromeTabKeyStep> fromFirst;
    fromFirst.append({ChromeTabKeyStep::Digit, 1});
    for (int i = 0; i < 8; ++i)
        fromFirst.append({ChromeTabKeyStep::NextTab, 0});
    expectPlan(8, 24, fromFirst, QStringLiteral("ninth tab from first anchor"));

    expectPlan(22, 24,
              {{ChromeTabKeyStep::Digit, 9}, {ChromeTabKeyStep::PreviousTab, 0}},
              QStringLiteral("tab before last from last anchor"));

    expectPlan(8, 10,
              {{ChromeTabKeyStep::Digit, 9}, {ChromeTabKeyStep::PreviousTab, 0}},
              QStringLiteral("prefer shorter route from last"));
}

void testInvalidInputs()
{
    expectPlan(-1, 10, {}, QStringLiteral("negative index"));
    expectPlan(10, 10, {}, QStringLiteral("out of range index"));
    expectPlan(0, 0, {}, QStringLiteral("empty tab list"));
}

} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    testDirectDigits();
    testNearestEndNavigation();
    testInvalidInputs();

    if (failures == 0)
        qInfo() << "All Chrome shortcut planner checks passed";
    return failures == 0 ? 0 : 1;
}
