// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#include "lunarcalendar.h"

#include <QCoreApplication>
#include <QDate>
#include <QDebug>
#include <QVariantList>
#include <QVariantMap>

namespace {

int failures = 0;

void expectEqual(const QString &actual, const QString &expected, const QString &label)
{
    if (actual == expected)
        return;
    ++failures;
    qCritical().noquote() << "FAIL" << label << "expected:" << expected << "actual:" << actual;
}

void expectTrue(bool value, const QString &label)
{
    if (value)
        return;
    ++failures;
    qCritical().noquote() << "FAIL" << label;
}

void testKnownDates()
{
    struct Case {
        QDate date;
        QString lunarText;
        QString fullLunar;
        QString festival;
    };

    const QList<Case> cases = {
        {QDate(1900, 1, 31), QStringLiteral("正月"),
         QStringLiteral("农历正月初一 · 鼠年"), QStringLiteral("春节")},
        {QDate(1933, 7, 22), QStringLiteral("三十"),
         QStringLiteral("农历闰五月三十 · 鸡年"), QString()},
        {QDate(1933, 7, 23), QStringLiteral("六月"),
         QStringLiteral("农历六月初一 · 鸡年"), QString()},
        {QDate(1978, 9, 2), QStringLiteral("三十"),
         QStringLiteral("农历七月三十 · 马年"), QString()},
        {QDate(1978, 10, 2), QStringLiteral("九月"),
         QStringLiteral("农历九月初一 · 马年"), QString()},
        {QDate(2023, 3, 22), QStringLiteral("闰二月"),
         QStringLiteral("农历闰二月初一 · 兔年"), QString()},
        {QDate(2025, 1, 29), QStringLiteral("正月"),
         QStringLiteral("农历正月初一 · 蛇年"), QStringLiteral("春节")},
        {QDate(2025, 10, 6), QStringLiteral("十五"),
         QStringLiteral("农历八月十五 · 蛇年"), QStringLiteral("中秋节")},
        {QDate(2026, 2, 16), QStringLiteral("廿九"),
         QStringLiteral("农历腊月廿九 · 蛇年"), QStringLiteral("除夕")},
        {QDate(2026, 2, 17), QStringLiteral("正月"),
         QStringLiteral("农历正月初一 · 马年"), QStringLiteral("春节")},
        {QDate(2026, 12, 15), QStringLiteral("初七"),
         QStringLiteral("农历冬月初七 · 马年"), QString()},
        {QDate(2050, 1, 23), QStringLiteral("正月"),
         QStringLiteral("农历正月初一 · 马年"), QStringLiteral("春节")},
        {QDate(2051, 2, 10), QStringLiteral("廿九"),
         QStringLiteral("农历腊月廿九 · 马年"), QStringLiteral("除夕")},
        {QDate(2051, 2, 11), QStringLiteral("正月"),
         QStringLiteral("农历正月初一 · 羊年"), QStringLiteral("春节")},
        {QDate(2100, 2, 9), QStringLiteral("正月"),
         QStringLiteral("农历正月初一 · 猴年"), QStringLiteral("春节")},
        {QDate(2100, 12, 31), QStringLiteral("腊月"),
         QStringLiteral("农历腊月初一 · 猴年"), QString()},
    };

    for (const Case &item : cases) {
        const QString prefix = item.date.toString(Qt::ISODate);
        expectEqual(LunarCalendar::lunarText(item.date), item.lunarText, prefix + QStringLiteral(" lunarText"));
        expectEqual(LunarCalendar::fullLunar(item.date), item.fullLunar, prefix + QStringLiteral(" fullLunar"));
        expectEqual(LunarCalendar::festival(item.date), item.festival, prefix + QStringLiteral(" festival"));
    }

    expectEqual(LunarCalendar::weekdayName(QDate(2026, 12, 15)),
                QStringLiteral("星期二"),
                QStringLiteral("2026-12-15 weekday"));
    expectTrue(LunarCalendar::fullLunar(QDate(2101, 1, 1)).isEmpty(),
               QStringLiteral("2101-01-01 is outside supported range"));
    expectTrue(LunarCalendar::fullLunar(QDate(1899, 12, 31)).isEmpty(),
               QStringLiteral("1899-12-31 is outside supported range"));
}

void testFullRange()
{
    const QDate first(1900, 1, 31);
    const QDate last(2100, 12, 31);
    int validDays = 0;

    for (QDate date = first; date <= last; date = date.addDays(1)) {
        const LunarCalendar::SolarDateInfo info = LunarCalendar::solarToLunar(date);
        if (!info.valid
                || info.lunarYear < LunarCalendar::MinSupportedYear
                || info.lunarYear > LunarCalendar::MaxSupportedYear
                || info.lunarMonth < 1 || info.lunarMonth > 12
                || info.lunarDay < 1 || info.lunarDay > 30
                || LunarCalendar::fullLunar(date).isEmpty()) {
            ++failures;
            qCritical().noquote() << "FAIL invalid conversion" << date.toString(Qt::ISODate)
                                  << info.lunarYear << info.lunarMonth << info.lunarDay
                                  << info.leapMonth << info.valid;
            return;
        }
        ++validDays;
    }

    expectTrue(validDays == first.daysTo(last) + 1,
               QStringLiteral("all supported Gregorian dates convert"));
}

void testMonthCells()
{
    for (int year = LunarCalendar::MinCalendarYear; year <= LunarCalendar::MaxCalendarYear; ++year) {
        for (int month = 1; month <= 12; ++month) {
            const QDate first(year, month, 1);
            const QVariantList cells = LunarCalendar::monthCells(year, month, QDate(2026, 12, 15));
            if (cells.size() % 7 != 0 || cells.size() < 28 || cells.size() > 42) {
                ++failures;
                qCritical() << "FAIL unexpected month cell count" << year << month << cells.size();
                return;
            }

            int populated = 0;
            for (const QVariant &cell : cells) {
                const QVariantMap map = cell.toMap();
                if (map.value(QStringLiteral("day")).toInt() > 0)
                    ++populated;
            }
            if (populated != first.daysInMonth()) {
                ++failures;
                qCritical() << "FAIL populated day count" << year << month
                            << populated << first.daysInMonth();
                return;
            }
        }
    }

    expectTrue(LunarCalendar::monthCells(1900, 1, QDate(1900, 1, 1)).isEmpty(),
               QStringLiteral("1900 calendar grid is outside supported calendar years"));
    expectTrue(LunarCalendar::monthCells(2101, 1, QDate(2026, 1, 1)).isEmpty(),
               QStringLiteral("2101 calendar grid is outside supported calendar years"));

    const QVariantList december = LunarCalendar::monthCells(2026, 12, QDate(2026, 12, 15));
    expectTrue(december.size() == 35, QStringLiteral("2026-12 has five calendar rows"));
    expectTrue(december.at(2).toMap().value(QStringLiteral("day")).toInt() == 1,
               QStringLiteral("2026-12-01 is the third Sunday-first cell"));
    expectTrue(december.at(16).toMap().value(QStringLiteral("isToday")).toBool(),
               QStringLiteral("2026-12-15 is marked as today"));
}

} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    testKnownDates();
    testFullRange();
    testMonthCells();

    if (failures == 0)
        qInfo() << "All lunar calendar checks passed";
    return failures == 0 ? 0 : 1;
}
