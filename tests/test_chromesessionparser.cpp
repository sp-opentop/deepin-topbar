// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#include "chromesessionparser.h"

#include <QCoreApplication>
#include <QDebug>
#include <QtEndian>

#include <algorithm>

namespace {

int failures = 0;

void expectTrue(bool value, const QString &label)
{
    if (value)
        return;
    ++failures;
    qCritical().noquote() << "FAIL" << label;
}

void expectEqual(int actual, int expected, const QString &label)
{
    if (actual == expected)
        return;
    ++failures;
    qCritical().noquote() << "FAIL" << label << "expected:" << expected << "actual:" << actual;
}

void expectEqual(const QString &actual, const QString &expected, const QString &label)
{
    if (actual == expected)
        return;
    ++failures;
    qCritical().noquote() << "FAIL" << label << "expected:" << expected << "actual:" << actual;
}

void appendLE16(QByteArray &out, quint16 value)
{
    char bytes[2];
    qToLittleEndian(value, bytes);
    out.append(bytes, 2);
}

void appendLE32(QByteArray &out, quint32 value)
{
    char bytes[4];
    qToLittleEndian(value, bytes);
    out.append(bytes, 4);
}

void appendLE64(QByteArray &out, quint64 value)
{
    char bytes[8];
    qToLittleEndian(value, bytes);
    out.append(bytes, 8);
}

void alignToFour(QByteArray &out)
{
    while (out.size() % 4 != 0)
        out.append('\0');
}

void appendString(QByteArray &out, const QString &value)
{
    const QByteArray bytes = value.toUtf8();
    appendLE32(out, static_cast<quint32>(bytes.size()));
    out.append(bytes);
    alignToFour(out);
}

void appendString16(QByteArray &out, const QString &value)
{
    appendLE32(out, static_cast<quint32>(value.size()));
    for (QChar ch : value) {
        char bytes[2];
        qToLittleEndian(static_cast<quint16>(ch.unicode()), bytes);
        out.append(bytes, 2);
    }
    alignToFour(out);
}

QByteArray command(quint8 id, const QByteArray &payload = {})
{
    QByteArray out;
    appendLE16(out, static_cast<quint16>(payload.size() + 1));
    out.append(static_cast<char>(id));
    out.append(payload);
    return out;
}

QByteArray intPair(qint32 first, qint32 second)
{
    QByteArray payload;
    appendLE32(payload, static_cast<quint32>(first));
    appendLE32(payload, static_cast<quint32>(second));
    return payload;
}

QByteArray closedPayload(qint32 id)
{
    QByteArray payload;
    appendLE32(payload, static_cast<quint32>(id));
    appendLE64(payload, 0);
    return payload;
}

QByteArray navigationPayload(qint32 tabId, int navigationIndex,
                             const QString &url, const QString &title)
{
    QByteArray pickle(4, '\0');
    appendLE32(pickle, static_cast<quint32>(tabId));
    appendLE32(pickle, static_cast<quint32>(navigationIndex));
    appendString(pickle, url);
    appendString16(pickle, title);

    // Remaining SerializedNavigationEntry fields. The presentation parser only
    // reads through the title, but keep the fixture faithful to Chromium.
    appendString(pickle, QString());
    appendLE32(pickle, 0);
    appendLE32(pickle, 0);
    appendString(pickle, QString());
    appendLE32(pickle, 2);
    appendString(pickle, QString());
    pickle.append('\0');
    alignToFour(pickle);
    appendLE64(pickle, 0);
    appendString16(pickle, QString());
    appendLE32(pickle, 0);
    appendLE32(pickle, 0);
    appendLE32(pickle, 0);
    appendLE64(pickle, ~quint64(0));
    appendLE64(pickle, ~quint64(0));
    appendLE64(pickle, ~quint64(0));
    appendLE32(pickle, 0);

    qToLittleEndian(static_cast<quint32>(pickle.size() - 4), pickle.data());
    return pickle;
}

QByteArray sessionFile(const QByteArray &commands, quint32 version = 3)
{
    QByteArray data("SNSS", 4);
    appendLE32(data, version);
    data.append(commands);
    return data;
}

const ChromeWindowInfo *findWindow(const ChromeSessionParseResult &result, quint32 id)
{
    for (const ChromeWindowInfo &window : result.windows) {
        if (window.id == id)
            return &window;
    }
    return nullptr;
}

void testGroupingSelectionAndTitles()
{
    QByteArray commands;
    commands += command(0, intPair(100, 10));
    commands += command(2, intPair(10, 0));
    commands += command(6, navigationPayload(10, 0, QStringLiteral("https://alpha.example/"),
                                             QStringLiteral("Alpha")));
    commands += command(0, intPair(100, 11));
    commands += command(2, intPair(11, 1));
    commands += command(6, navigationPayload(11, 0, QStringLiteral("https://beta.example/"),
                                             QStringLiteral("\u200bBeta\u2060")));
    commands += command(8, intPair(100, 1));

    commands += command(0, intPair(200, 20));
    commands += command(2, intPair(20, 0));
    commands += command(6, navigationPayload(20, 0,
                                             QStringLiteral("https://h5.example.com/pages/home?x=1"),
                                             QString()));
    commands += command(0, intPair(200, 21));
    commands += command(2, intPair(21, 1));
    commands += command(6, navigationPayload(21, 0, QStringLiteral("https://gamma.example/"),
                                             QStringLiteral("Gamma")));
    commands += command(8, intPair(200, 0));
    commands += command(12, intPair(20, 1).left(5));
    commands += command(20, intPair(100, 0).left(4));
    commands += command(255);

    const ChromeSessionParseResult result = ChromeSessionParser::parse(sessionFile(commands));
    expectTrue(result.valid, QStringLiteral("valid SNSS header"));
    expectTrue(result.complete, QStringLiteral("initial-state marker detected"));
    expectEqual(result.windows.size(), 2, QStringLiteral("window count"));
    expectEqual(result.tabCount, 4, QStringLiteral("tab count"));
    expectEqual(static_cast<int>(result.activeWindowId), 100, QStringLiteral("active window id"));

    const ChromeWindowInfo *first = findWindow(result, 100);
    expectTrue(first != nullptr, QStringLiteral("window 100 exists"));
    if (first) {
        expectEqual(first->tabs.size(), 2, QStringLiteral("window 100 tab count"));
        expectEqual(first->title, QStringLiteral("Beta"), QStringLiteral("sanitized selected title"));
        expectEqual(static_cast<int>(first->selectedTabId), 11, QStringLiteral("selected tab id"));
        if (first->tabs.size() == 2) {
            expectTrue(first->tabs.at(0).visualIndex == 0, QStringLiteral("tabs sorted by visual index"));
            expectTrue(first->tabs.at(1).selected, QStringLiteral("second tab selected"));
        }
    }

    const ChromeWindowInfo *second = findWindow(result, 200);
    expectTrue(second != nullptr, QStringLiteral("window 200 exists"));
    if (second && second->tabs.size() == 2) {
        expectEqual(second->tabs.at(0).title,
                    QStringLiteral("h5.example.com/pages/home"),
                    QStringLiteral("blank title falls back to URL"));
        expectTrue(second->tabs.at(0).pinned, QStringLiteral("pinned state applied"));
        expectTrue(second->tabs.at(0).selected, QStringLiteral("first tab selected"));
    }
}

void testClosePruneAndReorder()
{
    QByteArray commands;
    commands += command(0, intPair(300, 30));
    commands += command(2, intPair(30, 0));
    commands += command(6, navigationPayload(30, 0, QStringLiteral("https://one.example/"),
                                             QStringLiteral("One")));
    commands += command(6, navigationPayload(30, 1, QStringLiteral("https://two.example/"),
                                             QStringLiteral("Two")));
    commands += command(7, intPair(30, 1));

    commands += command(0, intPair(300, 31));
    commands += command(2, intPair(31, 1));
    commands += command(6, navigationPayload(31, 0, QStringLiteral("https://old-three.example/"),
                                             QStringLiteral("Old Three")));
    commands += command(6, navigationPayload(31, 1, QStringLiteral("https://three.example/"),
                                             QStringLiteral("Three")));
    commands += command(7, intPair(31, 1));
    commands += command(0, intPair(300, 32));
    commands += command(2, intPair(32, 2));
    commands += command(6, navigationPayload(32, 0, QStringLiteral("https://four.example/"),
                                             QStringLiteral("Four")));
    commands += command(0, intPair(400, 40));
    commands += command(2, intPair(40, 0));
    commands += command(6, navigationPayload(40, 0, QStringLiteral("https://removed.example/"),
                                             QStringLiteral("Removed window")));
    commands += command(255);

    // Reorder: tab 31 moves to the front, tab 30 becomes second. Close tab 32
    // and remove window 400. Prune the first navigation entry from tab 30.
    commands += command(2, intPair(31, 0));
    commands += command(2, intPair(30, 1));
    commands += command(8, intPair(300, 0));
    commands += command(16, closedPayload(32));
    commands += command(17, closedPayload(400));
    commands += command(11, intPair(31, 1));
    commands += command(24, []() {
        QByteArray payload;
        appendLE32(payload, 30);
        appendLE32(payload, 0);
        appendLE32(payload, 1);
        return payload;
    }());

    const ChromeSessionParseResult result = ChromeSessionParser::parse(sessionFile(commands));
    expectTrue(result.valid && result.complete, QStringLiteral("close/prune session parsed"));
    expectEqual(result.windows.size(), 1, QStringLiteral("closed window removed"));
    expectEqual(result.tabCount, 2, QStringLiteral("closed tab removed"));
    const ChromeWindowInfo *window = findWindow(result, 300);
    expectTrue(window != nullptr, QStringLiteral("window 300 retained"));
    if (window && window->tabs.size() == 2) {
        expectEqual(static_cast<int>(window->tabs.at(0).id), 31, QStringLiteral("tab reordered first"));
        expectEqual(static_cast<int>(window->tabs.at(1).id), 30, QStringLiteral("tab reordered second"));
        expectTrue(window->tabs.at(0).selected, QStringLiteral("selected tab follows visual index"));
        expectEqual(window->tabs.at(1).title, QStringLiteral("Two"),
                    QStringLiteral("selected navigation index follows front prune"));
    }
}

void testIncompleteAndUnsupportedSessions()
{
    QByteArray commands;
    commands += command(0, intPair(500, 50));
    commands += command(2, intPair(50, 0));
    commands += command(6, navigationPayload(50, 0, QStringLiteral("https://example.com/"),
                                             QStringLiteral("Example")));
    commands += command(255);
    const QByteArray complete = sessionFile(commands);

    ChromeSessionParseResult noMarker = ChromeSessionParser::parse(
        sessionFile(command(0, intPair(500, 50))));
    expectTrue(noMarker.valid, QStringLiteral("partial file still has valid header"));
    expectTrue(!noMarker.complete, QStringLiteral("partial file has no marker"));

    QByteArray truncatedTail = complete;
    appendLE16(truncatedTail, 100);
    truncatedTail.append(static_cast<char>(6));
    const ChromeSessionParseResult withTail = ChromeSessionParser::parse(truncatedTail);
    expectTrue(withTail.complete, QStringLiteral("truncated trailing command is ignored"));
    expectEqual(withTail.tabCount, 1, QStringLiteral("state before trailing command remains"));

    const ChromeSessionParseResult encrypted = ChromeSessionParser::parse(sessionFile(commands, 5));
    expectTrue(!encrypted.valid, QStringLiteral("encrypted session version is rejected"));
}

void testSanitizer()
{
    expectEqual(sanitizeChromeTitle(QStringLiteral("  \u200b\u2060A\u200d  B\u202c  ")),
                QStringLiteral("A B"), QStringLiteral("invisible formatting removed"));
}

} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    testGroupingSelectionAndTitles();
    testClosePruneAndReorder();
    testIncompleteAndUnsupportedSessions();
    testSanitizer();

    if (failures == 0)
        qInfo() << "All Chrome session parser checks passed";
    return failures == 0 ? 0 : 1;
}
