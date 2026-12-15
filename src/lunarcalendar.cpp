// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#include "lunarcalendar.h"

#include <QVariantMap>

namespace {

// Standard lunarInfo table covering lunar years 1900-2100. The 1933 and
// 1978 entries include historical corrections so the table matches
// astronomical Chinese-calendar data across the full supported range.
constexpr quint32 kLunarInfo[] = {
    0x04bd8, 0x04ae0, 0x0a570, 0x054d5, 0x0d260, 0x0d950, 0x16554, 0x056a0, 0x09ad0, 0x055d2,
    0x04ae0, 0x0a5b6, 0x0a4d0, 0x0d250, 0x1d255, 0x0b540, 0x0d6a0, 0x0ada2, 0x095b0, 0x14977,
    0x04970, 0x0a4b0, 0x0b4b5, 0x06a50, 0x06d40, 0x1ab54, 0x02b60, 0x09570, 0x052f2, 0x04970,
    0x06566, 0x0d4a0, 0x0ea50, 0x16a95, 0x05ad0, 0x02b60, 0x186e3, 0x092e0, 0x1c8d7, 0x0c950,
    0x0d4a0, 0x1d8a6, 0x0b550, 0x056a0, 0x1a5b4, 0x025d0, 0x092d0, 0x0d2b2, 0x0a950, 0x0b557,
    0x06ca0, 0x0b550, 0x15355, 0x04da0, 0x0a5b0, 0x14573, 0x052b0, 0x0a9a8, 0x0e950, 0x06aa0,
    0x0aea6, 0x0ab50, 0x04b60, 0x0aae4, 0x0a570, 0x05260, 0x0f263, 0x0d950, 0x05b57, 0x056a0,
    0x096d0, 0x04dd5, 0x04ad0, 0x0a4d0, 0x0d4d4, 0x0d250, 0x0d558, 0x0b540, 0x0b6a0, 0x195a6,
    0x095b0, 0x049b0, 0x0a974, 0x0a4b0, 0x0b27a, 0x06a50, 0x06d40, 0x0af46, 0x0ab60, 0x09570,
    0x04af5, 0x04970, 0x064b0, 0x074a3, 0x0ea50, 0x06b58, 0x05ac0, 0x0ab60, 0x096d5, 0x092e0,
    0x0c960, 0x0d954, 0x0d4a0, 0x0da50, 0x07552, 0x056a0, 0x0abb7, 0x025d0, 0x092d0, 0x0cab5,
    0x0a950, 0x0b4a0, 0x0baa4, 0x0ad50, 0x055d9, 0x04ba0, 0x0a5b0, 0x15176, 0x052b0, 0x0a930,
    0x07954, 0x06aa0, 0x0ad50, 0x05b52, 0x04b60, 0x0a6e6, 0x0a4e0, 0x0d260, 0x0ea65, 0x0d530,
    0x05aa0, 0x076a3, 0x096d0, 0x04afb, 0x04ad0, 0x0a4d0, 0x1d0b6, 0x0d250, 0x0d520, 0x0dd45,
    0x0b5a0, 0x056d0, 0x055b2, 0x049b0, 0x0a577, 0x0a4b0, 0x0aa50, 0x1b255, 0x06d20, 0x0ada0,
    0x14b63, 0x09370, 0x049f8, 0x04970, 0x064b0, 0x168a6, 0x0ea50, 0x06b20, 0x1a6c4, 0x0aae0,
    0x092e0, 0x0d2e3, 0x0c960, 0x0d557, 0x0d4a0, 0x0da50, 0x05d55, 0x056a0, 0x0a6d0, 0x055d4,
    0x052d0, 0x0a9b8, 0x0a950, 0x0b4a0, 0x0b6a6, 0x0ad50, 0x055a0, 0x0aba4, 0x0a5b0, 0x052b0,
    0x0b273, 0x06930, 0x07337, 0x06aa0, 0x0ad50, 0x14b55, 0x04b60, 0x0a570, 0x054e4, 0x0d160,
    0x0e968, 0x0d520, 0x0daa0, 0x16aa6, 0x056d0, 0x04ae0, 0x0a9d4, 0x0a2d0, 0x0d150, 0x0f252,
    0x0d520,
};

const QStringList &cnMonths()
{
    static const QStringList months = {
        QStringLiteral("正"), QStringLiteral("二"), QStringLiteral("三"), QStringLiteral("四"),
        QStringLiteral("五"), QStringLiteral("六"), QStringLiteral("七"), QStringLiteral("八"),
        QStringLiteral("九"), QStringLiteral("十"), QStringLiteral("冬"), QStringLiteral("腊"),
    };
    return months;
}

const QStringList &cnDays()
{
    static const QStringList days = {
        QStringLiteral("初一"), QStringLiteral("初二"), QStringLiteral("初三"), QStringLiteral("初四"),
        QStringLiteral("初五"), QStringLiteral("初六"), QStringLiteral("初七"), QStringLiteral("初八"),
        QStringLiteral("初九"), QStringLiteral("初十"), QStringLiteral("十一"), QStringLiteral("十二"),
        QStringLiteral("十三"), QStringLiteral("十四"), QStringLiteral("十五"), QStringLiteral("十六"),
        QStringLiteral("十七"), QStringLiteral("十八"), QStringLiteral("十九"), QStringLiteral("二十"),
        QStringLiteral("廿一"), QStringLiteral("廿二"), QStringLiteral("廿三"), QStringLiteral("廿四"),
        QStringLiteral("廿五"), QStringLiteral("廿六"), QStringLiteral("廿七"), QStringLiteral("廿八"),
        QStringLiteral("廿九"), QStringLiteral("三十"),
    };
    return days;
}

} // namespace

bool LunarCalendar::isSupportedYear(int year)
{
    return year >= MinSupportedYear && year <= MaxSupportedYear;
}

int LunarCalendar::leapMonth(int year)
{
    if (!isSupportedYear(year))
        return 0;
    return static_cast<int>(kLunarInfo[year - MinSupportedYear] & 0xf);
}

int LunarCalendar::leapDays(int year)
{
    if (!leapMonth(year))
        return 0;
    return (kLunarInfo[year - MinSupportedYear] & 0x10000) ? 30 : 29;
}

int LunarCalendar::monthDays(int year, int month)
{
    if (!isSupportedYear(year) || month < 1 || month > 12)
        return 0;
    return (kLunarInfo[year - MinSupportedYear] & (0x10000 >> month)) ? 30 : 29;
}

int LunarCalendar::yearDays(int year)
{
    int days = 0;
    for (int month = 1; month <= 12; ++month)
        days += monthDays(year, month);
    return days + leapDays(year);
}

LunarCalendar::SolarDateInfo LunarCalendar::solarToLunar(const QDate &date)
{
    SolarDateInfo result;
    if (!date.isValid() || date < QDate(1900, 1, 31) || date.year() > MaxSupportedYear)
        return result;

    qint64 offset = QDate(1900, 1, 31).daysTo(date);
    int lunarYear = MinSupportedYear;
    while (lunarYear <= MaxSupportedYear) {
        const int days = yearDays(lunarYear);
        if (offset < days)
            break;
        offset -= days;
        ++lunarYear;
    }

    if (lunarYear > MaxSupportedYear)
        return result;

    for (int month = 1; month <= 12; ++month) {
        const int normalDays = monthDays(lunarYear, month);
        if (offset < normalDays) {
            result.lunarYear = lunarYear;
            result.lunarMonth = month;
            result.lunarDay = static_cast<int>(offset) + 1;
            result.leapMonth = false;
            result.valid = true;
            return result;
        }
        offset -= normalDays;

        if (leapMonth(lunarYear) == month) {
            const int extraDays = leapDays(lunarYear);
            if (offset < extraDays) {
                result.lunarYear = lunarYear;
                result.lunarMonth = month;
                result.lunarDay = static_cast<int>(offset) + 1;
                result.leapMonth = true;
                result.valid = true;
                return result;
            }
            offset -= extraDays;
        }
    }

    return result;
}

QString LunarCalendar::lunarText(const QDate &date)
{
    const SolarDateInfo info = solarToLunar(date);
    if (!info.valid)
        return {};
    if (info.lunarDay == 1)
        return (info.leapMonth ? QStringLiteral("闰") : QString()) + cnMonths().at(info.lunarMonth - 1) + QStringLiteral("月");
    return cnDays().at(info.lunarDay - 1);
}

QString LunarCalendar::festival(const QDate &date)
{
    const SolarDateInfo info = solarToLunar(date);
    if (!info.valid)
        return {};

    if (!info.leapMonth) {
        if (info.lunarMonth == 1 && info.lunarDay == 1)
            return QStringLiteral("春节");
        if (info.lunarMonth == 1 && info.lunarDay == 15)
            return QStringLiteral("元宵节");
        if (info.lunarMonth == 2 && info.lunarDay == 2)
            return QStringLiteral("龙抬头");
        if (info.lunarMonth == 5 && info.lunarDay == 5)
            return QStringLiteral("端午节");
        if (info.lunarMonth == 7 && info.lunarDay == 7)
            return QStringLiteral("七夕");
        if (info.lunarMonth == 7 && info.lunarDay == 15)
            return QStringLiteral("中元节");
        if (info.lunarMonth == 8 && info.lunarDay == 15)
            return QStringLiteral("中秋节");
        if (info.lunarMonth == 9 && info.lunarDay == 9)
            return QStringLiteral("重阳节");
        if (info.lunarMonth == 12 && info.lunarDay == 8)
            return QStringLiteral("腊八节");
        if (info.lunarMonth == 12 && info.lunarDay == 23)
            return QStringLiteral("小年");

        // The day before the lunar new year is the last day of the 12th month.
        if (info.lunarMonth == 12 && info.lunarDay == monthDays(info.lunarYear, 12))
            return QStringLiteral("除夕");
    }

    switch (date.month() * 100 + date.day()) {
    case 101: return QStringLiteral("元旦");
    case 214: return QStringLiteral("情人节");
    case 308: return QStringLiteral("妇女节");
    case 312: return QStringLiteral("植树节");
    case 401: return QStringLiteral("愚人节");
    case 501: return QStringLiteral("劳动节");
    case 504: return QStringLiteral("青年节");
    case 601: return QStringLiteral("儿童节");
    case 701: return QStringLiteral("建党节");
    case 801: return QStringLiteral("建军节");
    case 910: return QStringLiteral("教师节");
    case 1001: return QStringLiteral("国庆节");
    case 1225: return QStringLiteral("圣诞节");
    default: return {};
    }
}

QString LunarCalendar::fullLunar(const QDate &date)
{
    const SolarDateInfo info = solarToLunar(date);
    if (!info.valid)
        return {};

    static const QString animals = QStringLiteral("鼠牛虎兔龙蛇马羊猴鸡狗猪");
    const int animalIndex = (info.lunarYear - MinSupportedYear) % animals.size();
    const QString animal = animalIndex >= 0 ? QString(animals.at(animalIndex)) : QString();
    return QStringLiteral("农历%1%2月%3 · %4年")
        .arg(info.leapMonth ? QStringLiteral("闰") : QString())
        .arg(cnMonths().at(info.lunarMonth - 1))
        .arg(cnDays().at(info.lunarDay - 1))
        .arg(animal);
}

QString LunarCalendar::weekdayName(const QDate &date)
{
    if (!date.isValid())
        return {};
    static const QStringList names = {
        QStringLiteral("星期一"), QStringLiteral("星期二"), QStringLiteral("星期三"),
        QStringLiteral("星期四"), QStringLiteral("星期五"), QStringLiteral("星期六"),
        QStringLiteral("星期日"),
    };
    return names.at(date.dayOfWeek() - 1);
}

QVariantList LunarCalendar::monthCells(int year, int month, const QDate &today)
{
    QVariantList cells;
    if (year < MinCalendarYear || year > MaxCalendarYear || month < 1 || month > 12)
        return cells;

    const QDate first(year, month, 1);
    if (!first.isValid())
        return cells;

    // Sunday-first grid, matching the weekday header: 日 一 二 三 四 五 六.
    const int leading = first.dayOfWeek() % 7;
    const int daysInMonth = first.daysInMonth();
    const int rowCount = (leading + daysInMonth + 6) / 7;
    const int total = rowCount * 7;
    cells.reserve(total);

    for (int index = 0; index < total; ++index) {
        const int day = index - leading + 1;
        QVariantMap cell;
        if (day >= 1 && day <= daysInMonth) {
            const QDate date(year, month, day);
            cell.insert(QStringLiteral("day"), day);
            cell.insert(QStringLiteral("lunarText"), lunarText(date));
            cell.insert(QStringLiteral("festival"), festival(date));
            cell.insert(QStringLiteral("isToday"), date == today);
            cell.insert(QStringLiteral("isWeekend"), date.dayOfWeek() == 6 || date.dayOfWeek() == 7);
        } else {
            cell.insert(QStringLiteral("day"), 0);
            cell.insert(QStringLiteral("lunarText"), QString());
            cell.insert(QStringLiteral("festival"), QString());
            cell.insert(QStringLiteral("isToday"), false);
            cell.insert(QStringLiteral("isWeekend"), false);
        }
        cells.append(cell);
    }
    return cells;
}
