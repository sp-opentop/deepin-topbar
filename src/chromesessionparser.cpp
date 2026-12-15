// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#include "chromesessionparser.h"

#include <QFileInfo>
#include <QMap>
#include <QUrl>
#include <QtEndian>

#include <algorithm>
#include <cstring>
#include <limits>

namespace {

constexpr quint8 kCommandSetTabWindow = 0;
constexpr quint8 kCommandSetTabIndexInWindow = 2;
constexpr quint8 kCommandTabNavigationPathPrunedFromBack = 5;
constexpr quint8 kCommandUpdateTabNavigation = 6;
constexpr quint8 kCommandSetSelectedNavigationIndex = 7;
constexpr quint8 kCommandSetSelectedTabInIndex = 8;
constexpr quint8 kCommandSetWindowType = 9;
constexpr quint8 kCommandTabNavigationPathPrunedFromFront = 11;
constexpr quint8 kCommandSetPinnedState = 12;
constexpr quint8 kCommandWindowBounds3 = 14;
constexpr quint8 kCommandTabClosed = 16;
constexpr quint8 kCommandWindowClosed = 17;
constexpr quint8 kCommandSetActiveWindow = 20;
constexpr quint8 kCommandTabNavigationPathPruned = 24;
constexpr quint8 kInitialStateMarker = 255;

constexpr qint32 kFileVersionWithMarker = 3;
constexpr char kFileSignature[] = {'S', 'N', 'S', 'S'};

constexpr int kMaxDisplayedTitleLength = 512;

quint16 readLittleEndian16(const char *data, int offset)
{
    return qFromLittleEndian<quint16>(data + offset);
}

quint32 readLittleEndian32(const char *data, int offset)
{
    return qFromLittleEndian<quint32>(data + offset);
}

qint32 readLittleEndianInt32(const char *data, int offset)
{
    return static_cast<qint32>(readLittleEndian32(data, offset));
}

QString normalizeTitleImpl(const QString &value)
{
    QString result;
    result.reserve(value.size());
    bool pendingSpace = false;
    for (int i = 0; i < value.size(); ++i) {
        const QChar ch = value.at(i);
        if (ch == QLatin1Char('\n') || ch == QLatin1Char('\r') || ch == QLatin1Char('\t')) {
            if (!result.isEmpty())
                pendingSpace = true;
            continue;
        }
        const QChar::Category category = ch.category();
        if (category == QChar::Other_Format || category == QChar::Other_Control)
            continue;
        if (ch.isSpace()) {
            if (!result.isEmpty())
                pendingSpace = true;
            continue;
        }
        if (pendingSpace) {
            result.append(QLatin1Char(' '));
            pendingSpace = false;
        }
        result.append(ch);
    }
    if (result.size() > kMaxDisplayedTitleLength)
        result.truncate(kMaxDisplayedTitleLength);
    return result;
}

bool looksLikeFilePath(const QString &value)
{
    return value.startsWith(QLatin1Char('/')) || value.startsWith(QStringLiteral("./"))
        || value.startsWith(QStringLiteral("../"));
}

QString displayTitleFromUrl(const QString &rawUrl)
{
    const QString cleanedRaw = normalizeTitleImpl(rawUrl);
    if (cleanedRaw.isEmpty())
        return QStringLiteral("新标签页");

    const QUrl url(cleanedRaw);
    if (!url.isValid())
        return cleanedRaw.size() <= 160 ? cleanedRaw : QStringLiteral("新标签页");

    const QString scheme = url.scheme().toLower();
    if (scheme == QStringLiteral("http") || scheme == QStringLiteral("https")) {
        QString host = url.host();
        if (host.isEmpty())
            host = url.authority();
        QString path = url.path();
        if (path == QStringLiteral("/"))
            path.clear();
        while (path.size() > 1 && path.endsWith(QLatin1Char('/')))
            path.chop(1);
        QString result = normalizeTitleImpl(host + path);
        if (!result.isEmpty())
            return result;
    } else if (scheme == QStringLiteral("file")) {
        const QString fileName = QFileInfo(url.toLocalFile()).fileName();
        if (!fileName.isEmpty())
            return normalizeTitleImpl(fileName);
    } else if (scheme == QStringLiteral("chrome") || scheme == QStringLiteral("edge")
               || scheme == QStringLiteral("brave")) {
        const QString host = url.host();
        if (host.isEmpty() || host == QStringLiteral("newtab"))
            return QStringLiteral("新标签页");
        const QString title = normalizeTitleImpl(host + url.path());
        if (!title.isEmpty())
            return title;
    } else if (!url.host().isEmpty()) {
        return normalizeTitleImpl(url.host());
    }

    if (looksLikeFilePath(cleanedRaw)) {
        const QString fileName = QFileInfo(cleanedRaw).fileName();
        if (!fileName.isEmpty())
            return normalizeTitleImpl(fileName);
    }
    return cleanedRaw.size() <= 160 ? cleanedRaw : QStringLiteral("新标签页");
}

class PickleReader {
public:
    PickleReader(const char *data, int size)
        : m_data(data), m_size(size), m_pos(4)
    {
    }

    int position() const { return m_pos; }
    int size() const { return m_size; }

    bool readInt32(qint32 *value)
    {
        if (!value || m_pos + 4 > m_size)
            return false;
        *value = readLittleEndianInt32(m_data, m_pos);
        m_pos += 4;
        return true;
    }

    bool readString(QString *value)
    {
        if (!value)
            return false;
        qint32 length = 0;
        if (!readInt32(&length) || length < 0 || length > m_size - m_pos)
            return false;
        *value = QString::fromUtf8(m_data + m_pos, length);
        m_pos += length;
        return skipPadding();
    }

    bool readString16(QString *value)
    {
        if (!value)
            return false;
        qint32 unitCount = 0;
        if (!readInt32(&unitCount) || unitCount < 0)
            return false;
        const qint64 byteCount = static_cast<qint64>(unitCount) * 2;
        if (byteCount > m_size - m_pos)
            return false;
        QVector<char16_t> units(unitCount);
        for (int i = 0; i < unitCount; ++i) {
            units[i] = static_cast<char16_t>(
                qFromLittleEndian<quint16>(m_data + m_pos + i * 2));
        }
        m_pos += static_cast<int>(byteCount);
        *value = QString::fromUtf16(units.constData(), unitCount);
        return skipPadding();
    }

private:
    bool skipPadding()
    {
        const int aligned = (m_pos + 3) & ~3;
        if (aligned > m_size)
            return false;
        m_pos = aligned;
        return true;
    }

    const char *m_data = nullptr;
    int m_size = 0;
    int m_pos = 0;
};

struct Navigation {
    QString title;
    QString url;
};

struct TabState {
    qint32 id = 0;
    qint32 windowId = 0;
    int visualIndex = 0;
    int selectedNavigationIndex = 0;
    bool pinned = false;
    QMap<int, Navigation> navigations;
};

struct WindowState {
    qint32 id = 0;
    int type = 0;
    int selectedTabVisualIndex = 0;
    qint32 selectedTabId = 0;
};

struct SessionState {
    QMap<qint32, WindowState> windows;
    QMap<qint32, TabState> tabs;
    qint32 activeWindowId = 0;
};

TabState &ensureTab(SessionState &state, qint32 id)
{
    auto it = state.tabs.find(id);
    if (it == state.tabs.end()) {
        TabState tab;
        tab.id = id;
        it = state.tabs.insert(id, tab);
    }
    return it.value();
}

WindowState &ensureWindow(SessionState &state, qint32 id)
{
    auto it = state.windows.find(id);
    if (it == state.windows.end()) {
        WindowState window;
        window.id = id;
        it = state.windows.insert(id, window);
    }
    return it.value();
}

bool parseNavigationPayload(const char *payload, int size, qint32 *tabId,
                            int *navigationIndex, Navigation *navigation)
{
    if (!payload || size < 4 || !tabId || !navigationIndex || !navigation)
        return false;
    const quint32 picklePayloadSize = readLittleEndian32(payload, 0);
    if (picklePayloadSize > static_cast<quint32>(std::numeric_limits<int>::max() - 4))
        return false;
    const qint64 totalSize = 4 + static_cast<qint64>(picklePayloadSize);
    if (totalSize > size)
        return false;

    PickleReader reader(payload, static_cast<int>(totalSize));
    QString title;
    if (!reader.readInt32(tabId) || !reader.readInt32(navigationIndex)
        || !reader.readString(&navigation->url) || !reader.readString16(&title)) {
        return false;
    }
    navigation->title = normalizeTitleImpl(title);
    return true;
}

void pruneNavigationPath(TabState &tab, int start, int count)
{
    if (count <= 0)
        return;
    if (tab.selectedNavigationIndex >= start
        && tab.selectedNavigationIndex < start + count) {
        tab.selectedNavigationIndex = start - 1;
    } else if (tab.selectedNavigationIndex >= start + count) {
        tab.selectedNavigationIndex -= count;
    }

    QMap<int, Navigation> remaining;
    for (auto it = tab.navigations.cbegin(); it != tab.navigations.cend(); ++it) {
        if (it.key() >= start && it.key() < start + count)
            continue;
        const int newIndex = it.key() >= start + count ? it.key() - count : it.key();
        remaining.insert(newIndex, it.value());
    }
    tab.navigations.swap(remaining);
}

const Navigation *currentNavigation(const TabState &tab)
{
    if (tab.navigations.isEmpty())
        return nullptr;
    auto it = tab.navigations.find(tab.selectedNavigationIndex);
    if (it != tab.navigations.end())
        return &it.value();
    if (tab.selectedNavigationIndex < tab.navigations.firstKey())
        return &tab.navigations.first();
    auto last = tab.navigations.end();
    --last;
    return &last.value();
}

void applyCommand(SessionState &state, quint8 commandId, const char *payload, int size,
                  bool *sawMarker)
{
    switch (commandId) {
    case kInitialStateMarker:
        if (sawMarker)
            *sawMarker = true;
        break;
    case kCommandSetTabWindow:
        if (size >= 8) {
            const qint32 windowId = readLittleEndianInt32(payload, 0);
            const qint32 tabId = readLittleEndianInt32(payload, 4);
            ensureWindow(state, windowId);
            ensureTab(state, tabId).windowId = windowId;
        }
        break;
    case kCommandSetTabIndexInWindow:
        if (size >= 8) {
            const qint32 tabId = readLittleEndianInt32(payload, 0);
            ensureTab(state, tabId).visualIndex = readLittleEndianInt32(payload, 4);
        }
        break;
    case kCommandUpdateTabNavigation: {
        qint32 tabId = 0;
        int navigationIndex = 0;
        Navigation navigation;
        if (parseNavigationPayload(payload, size, &tabId, &navigationIndex, &navigation)) {
            TabState &tab = ensureTab(state, tabId);
            tab.navigations.insert(navigationIndex, navigation);
        }
        break;
    }
    case kCommandSetSelectedNavigationIndex:
        if (size >= 8) {
            const qint32 tabId = readLittleEndianInt32(payload, 0);
            ensureTab(state, tabId).selectedNavigationIndex =
                readLittleEndianInt32(payload, 4);
        }
        break;
    case kCommandSetSelectedTabInIndex:
        if (size >= 8) {
            const qint32 windowId = readLittleEndianInt32(payload, 0);
            const int visualIndex = readLittleEndianInt32(payload, 4);
            WindowState &window = ensureWindow(state, windowId);
            window.selectedTabVisualIndex = visualIndex;
            for (auto it = state.tabs.cbegin(); it != state.tabs.cend(); ++it) {
                if (it.value().windowId == windowId && it.value().visualIndex == visualIndex) {
                    window.selectedTabId = it.key();
                    break;
                }
            }
        }
        break;
    case kCommandSetWindowType:
        if (size >= 8) {
            const qint32 windowId = readLittleEndianInt32(payload, 0);
            ensureWindow(state, windowId).type = readLittleEndianInt32(payload, 4);
        }
        break;
    case kCommandTabNavigationPathPrunedFromBack:
        if (size >= 8) {
            const qint32 tabId = readLittleEndianInt32(payload, 0);
            const int firstRemoved = readLittleEndianInt32(payload, 4);
            auto it = state.tabs.find(tabId);
            if (it != state.tabs.end()) {
                TabState &tab = it.value();
                if (tab.selectedNavigationIndex >= firstRemoved
                    && !tab.navigations.isEmpty()) {
                    tab.selectedNavigationIndex = firstRemoved - 1;
                }
                for (auto navIt = tab.navigations.lowerBound(firstRemoved);
                     navIt != tab.navigations.end();) {
                    navIt = tab.navigations.erase(navIt);
                }
            }
        }
        break;
    case kCommandTabNavigationPathPrunedFromFront:
        if (size >= 8) {
            const qint32 tabId = readLittleEndianInt32(payload, 0);
            const int removedCount = readLittleEndianInt32(payload, 4);
            auto it = state.tabs.find(tabId);
            if (it != state.tabs.end())
                pruneNavigationPath(*it, 0, removedCount);
        }
        break;
    case kCommandSetPinnedState:
        if (size >= 5) {
            const qint32 tabId = readLittleEndianInt32(payload, 0);
            ensureTab(state, tabId).pinned = payload[4] != 0;
        }
        break;
    case kCommandWindowBounds3:
        // Bounds are not needed for presentation; keep the command parser aware
        // of the payload so future fields cannot confuse command framing.
        if (size >= 4)
            ensureWindow(state, readLittleEndianInt32(payload, 0));
        break;
    case kCommandTabClosed:
        if (size >= 4)
            state.tabs.remove(readLittleEndianInt32(payload, 0));
        break;
    case kCommandWindowClosed:
        if (size >= 4) {
            const qint32 windowId = readLittleEndianInt32(payload, 0);
            state.windows.remove(windowId);
            for (auto it = state.tabs.begin(); it != state.tabs.end();) {
                if (it.value().windowId == windowId)
                    it = state.tabs.erase(it);
                else
                    ++it;
            }
        }
        break;
    case kCommandSetActiveWindow:
        if (size >= 4)
            state.activeWindowId = readLittleEndianInt32(payload, 0);
        break;
    case kCommandTabNavigationPathPruned:
        if (size >= 12) {
            const qint32 tabId = readLittleEndianInt32(payload, 0);
            const int start = readLittleEndianInt32(payload, 4);
            const int count = readLittleEndianInt32(payload, 8);
            auto it = state.tabs.find(tabId);
            if (it != state.tabs.end())
                pruneNavigationPath(*it, start, count);
        }
        break;
    default:
        break;
    }
}

} // namespace

QString sanitizeChromeTitle(const QString &value)
{
    return normalizeTitleImpl(value);
}

ChromeSessionParseResult ChromeSessionParser::parse(const QByteArray &data)
{
    ChromeSessionParseResult result;
    if (data.size() < 8 || std::memcmp(data.constData(), kFileSignature, 4) != 0)
        return result;
    if (readLittleEndianInt32(data.constData(), 4) != kFileVersionWithMarker)
        return result;

    result.valid = true;
    SessionState state;
    bool sawMarker = false;

    int offset = 8;
    while (offset + 2 <= data.size()) {
        const quint16 commandSize = readLittleEndian16(data.constData(), offset);
        offset += 2;
        if (commandSize < 1 || offset + commandSize > data.size())
            break;
        const quint8 commandId = static_cast<quint8>(data.at(offset));
        const int payloadSize = commandSize - 1;
        const char *payload = data.constData() + offset + 1;
        offset += commandSize;
        applyCommand(state, commandId, payload, payloadSize, &sawMarker);
    }

    result.complete = sawMarker;
    result.activeWindowId = static_cast<quint32>(state.activeWindowId);

    for (auto windowIt = state.windows.cbegin(); windowIt != state.windows.cend(); ++windowIt) {
        const WindowState &windowState = windowIt.value();
        QVector<TabState> windowTabs;
        for (auto tabIt = state.tabs.cbegin(); tabIt != state.tabs.cend(); ++tabIt) {
            if (tabIt.value().windowId == windowState.id)
                windowTabs.append(tabIt.value());
        }
        if (windowTabs.isEmpty())
            continue;

        std::sort(windowTabs.begin(), windowTabs.end(), [](const TabState &a, const TabState &b) {
            if (a.visualIndex != b.visualIndex)
                return a.visualIndex < b.visualIndex;
            return a.id < b.id;
        });

        int selectedPosition = -1;
        for (int i = 0; i < windowTabs.size(); ++i) {
            if (windowTabs.at(i).visualIndex != windowState.selectedTabVisualIndex)
                continue;
            if (selectedPosition < 0 || windowTabs.at(i).id == windowState.selectedTabId) {
                selectedPosition = i;
                if (windowTabs.at(i).id == windowState.selectedTabId)
                    break;
            }
        }
        if (selectedPosition < 0 && windowState.selectedTabId != 0) {
            for (int i = 0; i < windowTabs.size(); ++i) {
                if (windowTabs.at(i).id == windowState.selectedTabId) {
                    selectedPosition = i;
                    break;
                }
            }
        }
        if (selectedPosition < 0)
            selectedPosition = 0;

        ChromeWindowInfo window;
        window.id = static_cast<quint32>(windowState.id);
        window.type = windowState.type;
        window.tabs.reserve(windowTabs.size());

        for (int i = 0; i < windowTabs.size(); ++i) {
            const TabState &tabState = windowTabs.at(i);
            ChromeTabInfo tab;
            tab.id = static_cast<quint32>(tabState.id);
            tab.visualIndex = tabState.visualIndex;
            tab.pinned = tabState.pinned;
            tab.selected = i == selectedPosition;

            const Navigation *navigation = currentNavigation(tabState);
            if (navigation) {
                tab.title = !navigation->title.isEmpty()
                    ? navigation->title
                    : displayTitleFromUrl(navigation->url);
            }
            if (tab.title.isEmpty())
                tab.title = QStringLiteral("新标签页");
            window.tabs.append(tab);
            ++result.tabCount;
        }

        window.selectedTabId = window.tabs.at(selectedPosition).id;
        window.title = window.tabs.at(selectedPosition).title;
        result.windows.append(window);
    }

    return result;
}
