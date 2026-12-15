// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#pragma once

#include <QDate>
#include <QString>
#include <QVariantList>

class LunarCalendar final
{
public:
    static constexpr int MinSupportedYear = 1900;
    static constexpr int MaxSupportedYear = 2100;
    static constexpr int MinCalendarYear = 1901;
    static constexpr int MaxCalendarYear = 2100;

    struct SolarDateInfo {
        int lunarYear = 0;
        int lunarMonth = 0;
        int lunarDay = 0;
        bool leapMonth = false;
        bool valid = false;
    };

    static SolarDateInfo solarToLunar(const QDate &date);
    static QString lunarText(const QDate &date);
    static QString festival(const QDate &date);
    static QString fullLunar(const QDate &date);
    static QString weekdayName(const QDate &date);
    static QVariantList monthCells(int year, int month, const QDate &today);

private:
    static bool isSupportedYear(int year);
    static int leapMonth(int year);
    static int leapDays(int year);
    static int monthDays(int year, int month);
    static int yearDays(int year);
};
