// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#include "chrometabprovider.h"

#include "x11windowtracker.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>
#include <QtEndian>

#include <algorithm>
#include <numeric>

#include <X11/Xlib.h>
#include <X11/extensions/XTest.h>
#include <X11/keysym.h>

namespace {

constexpr int kPollIntervalMs = 1200;
constexpr qint64 kMaxSessionFileBytes = 128LL * 1024LL * 1024LL;

QString normalizedBrowserId(const QString &path)
{
    const QString lower = QDir::cleanPath(path).toLower();
    if (lower.contains(QStringLiteral("/google-chrome-unstable/"))
        || lower.endsWith(QStringLiteral("/google-chrome-unstable"))) {
        return QStringLiteral("google-chrome-unstable");
    }
    if (lower.contains(QStringLiteral("/google-chrome-beta/"))
        || lower.endsWith(QStringLiteral("/google-chrome-beta"))) {
        return QStringLiteral("google-chrome-beta");
    }
    if (lower.contains(QStringLiteral("/google-chrome/"))
        || lower.endsWith(QStringLiteral("/google-chrome"))) {
        return QStringLiteral("google-chrome");
    }
    if (lower.contains(QStringLiteral("/chromium/"))
        || lower.endsWith(QStringLiteral("/chromium"))) {
        return QStringLiteral("chromium");
    }
    if (lower.contains(QStringLiteral("/microsoft-edge"))) {
        return QStringLiteral("microsoft-edge");
    }
    if (lower.contains(QStringLiteral("/brave-browser/"))
        || lower.endsWith(QStringLiteral("/brave-browser"))
        || lower.contains(QStringLiteral("/brave/"))) {
        return QStringLiteral("brave-browser");
    }
    return {};
}

QString browserIdFromExecutable(const QString &executablePath)
{
    const QString lower = executablePath.toLower();
    if (lower.contains(QStringLiteral("/google/chrome")))
        return QStringLiteral("google-chrome");
    const QString id = normalizedBrowserId(QFileInfo(lower).absolutePath());
    if (!id.isEmpty())
        return id;
    const QString name = QFileInfo(lower).fileName();
    if (name.contains(QStringLiteral("chromium")))
        return QStringLiteral("chromium");
    if (name.contains(QStringLiteral("chrome")))
        return QStringLiteral("google-chrome");
    if (name == QStringLiteral("msedge"))
        return QStringLiteral("microsoft-edge");
    if (name.startsWith(QStringLiteral("brave")))
        return QStringLiteral("brave-browser");
    return {};
}

bool looksLikeBrowserExecutable(const QString &executablePath)
{
    const QString name = QFileInfo(executablePath).fileName().toLower();
    return name == QStringLiteral("chrome") || name == QStringLiteral("google-chrome")
        || name == QStringLiteral("google-chrome-stable")
        || name == QStringLiteral("chromium") || name == QStringLiteral("chromium-browser")
        || name == QStringLiteral("msedge") || name == QStringLiteral("brave")
        || name == QStringLiteral("brave-browser");
}

QString appNameForBrowserId(const QString &browserId)
{
    if (browserId == QStringLiteral("google-chrome"))
        return QStringLiteral("Google Chrome");
    if (browserId == QStringLiteral("google-chrome-beta"))
        return QStringLiteral("Google Chrome Beta");
    if (browserId == QStringLiteral("google-chrome-unstable"))
        return QStringLiteral("Google Chrome Unstable");
    if (browserId == QStringLiteral("chromium"))
        return QStringLiteral("Chromium");
    if (browserId == QStringLiteral("microsoft-edge"))
        return QStringLiteral("Microsoft Edge");
    if (browserId == QStringLiteral("brave-browser"))
        return QStringLiteral("Brave");
    return browserId;
}

QString browserIdFromWindow(const QVariantMap &window)
{
    const QString haystack = (window.value(QStringLiteral("appName")).toString()
                              + QLatin1Char(' ')
                              + window.value(QStringLiteral("wmClass")).toString())
                                 .toLower();
    if (haystack.contains(QStringLiteral("chromium")))
        return QStringLiteral("chromium");
    if (haystack.contains(QStringLiteral("google-chrome-beta"))
        || haystack.contains(QStringLiteral("google chrome beta"))) {
        return QStringLiteral("google-chrome-beta");
    }
    if (haystack.contains(QStringLiteral("google-chrome-unstable"))
        || haystack.contains(QStringLiteral("google chrome unstable"))) {
        return QStringLiteral("google-chrome-unstable");
    }
    if (haystack.contains(QStringLiteral("google-chrome"))
        || haystack.contains(QStringLiteral("google chrome"))) {
        return QStringLiteral("google-chrome");
    }
    if (haystack.contains(QStringLiteral("microsoft-edge"))
        || haystack.contains(QStringLiteral("microsoft edge"))
        || haystack.contains(QStringLiteral("msedge"))) {
        return QStringLiteral("microsoft-edge");
    }
    if (haystack.contains(QStringLiteral("brave")))
        return QStringLiteral("brave-browser");
    return {};
}

QString matchTitle(const QString &rawTitle)
{
    QString title = rawTitle.trimmed();
    static const QStringList suffixes = {
        QStringLiteral(" - Google Chrome Beta"),
        QStringLiteral(" - Google Chrome Unstable"),
        QStringLiteral(" - Google Chrome"),
        QStringLiteral(" - Chromium"),
        QStringLiteral(" - Microsoft Edge"),
        QStringLiteral(" - Brave"),
    };
    for (const QString &suffix : suffixes) {
        if (title.endsWith(suffix, Qt::CaseInsensitive)) {
            title.chop(suffix.size());
            break;
        }
    }
    return sanitizeChromeTitle(title).toCaseFolded();
}

bool titlesAreSimilar(const QString &left, const QString &right)
{
    if (left.isEmpty() || right.isEmpty())
        return false;
    if (left == right)
        return true;
    const int shorter = qMin(left.size(), right.size());
    return shorter >= 3 && (left.contains(right) || right.contains(left));
}

bool isParseableSessionFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const QByteArray header = file.read(8);
    if (header.size() < 8 || !header.startsWith("SNSS"))
        return false;
    return qFromLittleEndian<quint32>(header.constData() + 4) == 3U;
}

QString readProcessCommandLine(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const QByteArray raw = file.read(4096);
    QString command = QString::fromLocal8Bit(raw);
    command.replace(QChar::Null, QLatin1Char(' '));
    return command;
}

QString profileDirectoryForSessionFile(const QString &sessionPath)
{
    const QFileInfo fileInfo(sessionPath);
    const QDir sessionsDir = fileInfo.absoluteDir();
    if (sessionsDir.dirName() != QStringLiteral("Sessions"))
        return {};
    return QFileInfo(sessionsDir.absolutePath()).absolutePath();
}

QStringList fileSignature(const QVector<QString> &paths)
{
    QStringList signature;
    signature.reserve(paths.size());
    for (const QString &path : paths) {
        const QFileInfo info(path);
        signature.append(QStringLiteral("%1|%2|%3")
                             .arg(path)
                             .arg(info.size())
                             .arg(info.lastModified().toMSecsSinceEpoch()));
    }
    return signature;
}

} // namespace

// XTest lets us reuse Chrome's own tab-strip shortcuts after the target Chrome
// window has become active. Events are paced on the Qt event loop so repeated
// Page Down/Page Up steps are processed in order without blocking the top bar.
class ChromeShortcutInjector final : public QObject
{
public:
    explicit ChromeShortcutInjector(QObject *parent = nullptr)
        : QObject(parent)
    {
        m_timer.setSingleShot(true);
        connect(&m_timer, &QTimer::timeout, this, &ChromeShortcutInjector::sendNext);
    }

    ~ChromeShortcutInjector() override
    {
        closeDisplay();
    }

    bool start(const QVector<ChromeTabKeyStep> &steps)
    {
        closeDisplay();
        if (steps.isEmpty())
            return false;

        Display *display = XOpenDisplay(nullptr);
        if (!display)
            return false;

        int eventBase = 0;
        int errorBase = 0;
        int majorVersion = 0;
        int minorVersion = 0;
        if (!XTestQueryExtension(display, &eventBase, &errorBase,
                                 &majorVersion, &minorVersion)) {
            XCloseDisplay(display);
            return false;
        }

        const KeyCode controlKey = XKeysymToKeycode(display, XK_Control_L);
        if (!controlKey) {
            XCloseDisplay(display);
            return false;
        }

        QVector<unsigned int> keyCodes;
        keyCodes.reserve(steps.size());
        for (const ChromeTabKeyStep &step : steps) {
            if (step.kind == ChromeTabKeyStep::Digit
                && (step.digit < 1 || step.digit > 9)) {
                XCloseDisplay(display);
                return false;
            }

            KeySym symbol = NoSymbol;
            switch (step.kind) {
            case ChromeTabKeyStep::Digit:
                symbol = static_cast<KeySym>(XK_1 + step.digit - 1);
                break;
            case ChromeTabKeyStep::NextTab:
                symbol = XK_Page_Down;
                break;
            case ChromeTabKeyStep::PreviousTab:
                symbol = XK_Page_Up;
                break;
            }
            if (symbol == NoSymbol) {
                XCloseDisplay(display);
                return false;
            }
            const KeyCode keyCode = XKeysymToKeycode(display, symbol);
            if (!keyCode) {
                XCloseDisplay(display);
                return false;
            }
            keyCodes.append(keyCode);
        }

        m_display = display;
        m_controlKey = controlKey;
        m_keyCodes = keyCodes;
        m_keyIndex = 0;
        m_phase = PressKey;
        m_pressedKey = 0;
        m_controlDown = false;

        if (!fakeKey(controlKey, true)) {
            closeDisplay();
            return false;
        }
        m_controlDown = true;
        m_timer.start(14);
        return true;
    }

    void cancel()
    {
        closeDisplay();
    }

private:
    enum Phase {
        PressKey,
        ReleaseKey,
    };

    bool fakeKey(unsigned int keyCode, bool pressed)
    {
        if (!m_display || !keyCode)
            return false;
        if (!XTestFakeKeyEvent(m_display, keyCode, pressed ? True : False, 0))
            return false;
        XFlush(m_display);
        return true;
    }

    void sendNext()
    {
        if (!m_display || m_keyIndex >= m_keyCodes.size()) {
            closeDisplay();
            return;
        }

        if (m_phase == PressKey) {
            const unsigned int keyCode = m_keyCodes.at(m_keyIndex);
            if (!fakeKey(keyCode, true)) {
                closeDisplay();
                return;
            }
            m_pressedKey = keyCode;
            m_phase = ReleaseKey;
            m_timer.start(18);
            return;
        }

        if (!fakeKey(m_pressedKey, false)) {
            closeDisplay();
            return;
        }
        m_pressedKey = 0;
        ++m_keyIndex;
        if (m_keyIndex >= m_keyCodes.size()) {
            closeDisplay();
            return;
        }
        m_phase = PressKey;
        m_timer.start(24);
    }

    void closeDisplay()
    {
        m_timer.stop();
        if (!m_display) {
            m_keyCodes.clear();
            m_pressedKey = 0;
            m_controlDown = false;
            return;
        }

        if (m_pressedKey)
            XTestFakeKeyEvent(m_display, m_pressedKey, False, 0);
        if (m_controlDown)
            XTestFakeKeyEvent(m_display, m_controlKey, False, 0);
        XFlush(m_display);
        XCloseDisplay(m_display);

        m_display = nullptr;
        m_controlKey = 0;
        m_pressedKey = 0;
        m_controlDown = false;
        m_keyIndex = 0;
        m_phase = PressKey;
        m_keyCodes.clear();
    }

    Display *m_display = nullptr;
    unsigned int m_controlKey = 0;
    unsigned int m_pressedKey = 0;
    QVector<unsigned int> m_keyCodes;
    int m_keyIndex = 0;
    Phase m_phase = PressKey;
    bool m_controlDown = false;
    QTimer m_timer;
};

ChromiumTabProvider::ChromiumTabProvider(X11WindowTracker *windowTracker, QObject *parent)
    : QObject(parent)
    , m_windowTracker(windowTracker)
    , m_shortcutInjector(new ChromeShortcutInjector(this))
{
    m_pollTimer.setInterval(kPollIntervalMs);
    connect(&m_pollTimer, &QTimer::timeout, this, &ChromiumTabProvider::refresh);

    m_tabSwitchTimer.setInterval(25);
    connect(&m_tabSwitchTimer, &QTimer::timeout,
            this, &ChromiumTabProvider::pollPendingTabSwitch);

    if (m_windowTracker) {
        connect(m_windowTracker, &X11WindowTracker::windowsChanged,
                this, &ChromiumTabProvider::rematchWindows);
    }
}

void ChromiumTabProvider::start()
{
    refresh();
    if (!m_pollTimer.isActive())
        m_pollTimer.start();
}

QVector<ChromiumTabProvider::X11WindowInfo> ChromiumTabProvider::readX11Windows() const
{
    QVector<X11WindowInfo> result;
    if (!m_windowTracker)
        return result;

    const QVariantList windows = m_windowTracker->windows();
    result.reserve(windows.size());
    for (const QVariant &entry : windows) {
        const QVariantMap map = entry.toMap();
        X11WindowInfo window;
        window.id = map.value(QStringLiteral("id")).toULongLong();
        window.title = map.value(QStringLiteral("title")).toString();
        window.appName = map.value(QStringLiteral("appName")).toString();
        window.wmClass = map.value(QStringLiteral("wmClass")).toString();
        window.browserId = browserIdFromWindow(map);
        window.active = map.value(QStringLiteral("active")).toBool();
        if (window.id != 0 && !window.browserId.isEmpty())
            result.append(window);
    }
    return result;
}

QVector<ChromiumTabProvider::SessionFile>
ChromiumTabProvider::discoverSessionFiles(const QSet<QString> &neededBrowsers) const
{
    QVector<SessionFile> result;
    if (neededBrowsers.isEmpty())
        return result;

    QSet<QString> seenPaths;
    QSet<QString> browsersWithOpenSession;

    const auto appendSession = [&](const QString &candidatePath, const QString &browserId) {
        if (candidatePath.isEmpty() || browserId.isEmpty())
            return;
        const QString canonical = QFileInfo(candidatePath).canonicalFilePath();
        if (canonical.isEmpty() || seenPaths.contains(canonical)
            || !isParseableSessionFile(canonical)) {
            return;
        }
        const QFileInfo info(canonical);
        if (info.size() <= 0 || info.size() > kMaxSessionFileBytes)
            return;
        seenPaths.insert(canonical);
        SessionFile file;
        file.path = canonical;
        file.browserId = browserId;
        file.appName = appNameForBrowserId(browserId);
        file.size = info.size();
        file.modifiedMs = info.lastModified().toMSecsSinceEpoch();
        result.append(file);
    };

    QDir procDir(QStringLiteral("/proc"));
    const QStringList pidNames = procDir.entryList(
        QDir::Dirs | QDir::NoDotAndDotDot | QDir::System, QDir::Name);
    for (const QString &pidName : pidNames) {
        bool isPid = false;
        pidName.toUInt(&isPid);
        if (!isPid)
            continue;

        const QString procPath = QStringLiteral("/proc/") + pidName;
        QString executable = QFileInfo(procPath + QStringLiteral("/exe")).symLinkTarget();
        if (executable.endsWith(QStringLiteral(" (deleted)")))
            executable.chop(10);
        if (!looksLikeBrowserExecutable(executable))
            continue;

        const QString commandLine = readProcessCommandLine(procPath + QStringLiteral("/cmdline"));
        if (commandLine.contains(QStringLiteral("--type=")))
            continue;

        const QString fallbackBrowserId = browserIdFromExecutable(executable);
        if (!fallbackBrowserId.isEmpty())
            browsersWithOpenSession.insert(fallbackBrowserId);

        QDir fdDir(procPath + QStringLiteral("/fd"));
        const QStringList fdNames = fdDir.entryList(
            QDir::AllEntries | QDir::NoDotAndDotDot | QDir::System, QDir::Name);
        for (const QString &fdName : fdNames) {
            QString target = QFileInfo(fdDir.filePath(fdName)).symLinkTarget();
            if (target.endsWith(QStringLiteral(" (deleted)")))
                continue;
            if (!target.contains(QStringLiteral("/Sessions/Session_")))
                continue;

            const QString profileDir = profileDirectoryForSessionFile(target);
            QString browserId = normalizedBrowserId(profileDir);
            if (browserId.isEmpty())
                browserId = fallbackBrowserId;
            if (browserId.isEmpty())
                continue;

            browsersWithOpenSession.insert(browserId);
            appendSession(target, browserId);
        }
    }

    QSet<QString> missingBrowsers = neededBrowsers;
    for (const SessionFile &file : result)
        missingBrowsers.remove(file.browserId);
    for (const QString &browserId : browsersWithOpenSession) {
        if (!neededBrowsers.contains(browserId))
            missingBrowsers.insert(browserId);
    }

    // Fallback for environments where /proc file descriptors are restricted.
    if (!missingBrowsers.isEmpty()) {
        const QString configRoot = QStandardPaths::writableLocation(
            QStandardPaths::ConfigLocation);
        const QStringList roots = {
            QStringLiteral("google-chrome"),
            QStringLiteral("google-chrome-beta"),
            QStringLiteral("google-chrome-unstable"),
            QStringLiteral("chromium"),
            QStringLiteral("microsoft-edge"),
            QStringLiteral("BraveSoftware/Brave-Browser"),
        };
        for (const QString &root : roots) {
            const QString rootPath = configRoot + QLatin1Char('/') + root;
            const QString browserId = normalizedBrowserId(rootPath + QStringLiteral("/Default"));
            if (browserId.isEmpty() || !missingBrowsers.contains(browserId))
                continue;

            QDir browserDir(rootPath);
            const QStringList profiles = browserDir.entryList(
                QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
            for (const QString &profile : profiles) {
                QDir sessionsDir(rootPath + QLatin1Char('/') + profile
                                 + QStringLiteral("/Sessions"));
                if (!sessionsDir.exists())
                    continue;
                QFileInfoList files = sessionsDir.entryInfoList(
                    {QStringLiteral("Session_*")}, QDir::Files | QDir::Readable, QDir::Time);
                for (const QFileInfo &info : files) {
                    appendSession(info.absoluteFilePath(), browserId);
                    if (seenPaths.contains(info.canonicalFilePath()))
                        break;
                }
            }
        }
    }

    std::sort(result.begin(), result.end(), [](const SessionFile &left, const SessionFile &right) {
        if (left.browserId != right.browserId)
            return left.browserId < right.browserId;
        return left.path < right.path;
    });
    return result;
}

void ChromiumTabProvider::loadSessionFiles(const QVector<SessionFile> &files)
{
    QVector<SessionWindow> parsedWindows;
    bool allComplete = true;

    for (const SessionFile &file : files) {
        QFile source(file.path);
        if (!source.open(QIODevice::ReadOnly)) {
            allComplete = false;
            continue;
        }
        const QByteArray data = source.readAll();
        if (data.isEmpty() || data.size() > kMaxSessionFileBytes) {
            allComplete = false;
            continue;
        }

        const ChromeSessionParseResult parsed = ChromeSessionParser::parse(data);
        if (!parsed.valid || !parsed.complete) {
            allComplete = false;
            continue;
        }

        for (const ChromeWindowInfo &window : parsed.windows) {
            if (window.tabs.isEmpty())
                continue;
            SessionWindow item;
            item.browserId = file.browserId;
            item.appName = file.appName;
            item.id = window.id;
            item.selectedTabId = window.selectedTabId;
            item.type = window.type;
            item.active = window.id != 0 && window.id == parsed.activeWindowId;
            item.title = window.title;
            item.matchTitle = matchTitle(window.title);
            item.matchTitles.append(item.matchTitle);
            for (const ChromeTabInfo &tab : window.tabs) {
                const QString normalized = matchTitle(tab.title);
                if (!normalized.isEmpty() && !item.matchTitles.contains(normalized))
                    item.matchTitles.append(normalized);
            }
            item.tabs = window.tabs;
            parsedWindows.append(item);
        }
    }

    m_sessionWindows = parsedWindows;
    m_hasSnapshot = true;
    if (allComplete) {
        QVector<QString> paths;
        paths.reserve(files.size());
        for (const SessionFile &file : files)
            paths.append(file.path);
        m_lastFileSignature = fileSignature(paths);
    } else {
        m_lastFileSignature.clear();
    }
    rematchWindows();
}

void ChromiumTabProvider::clearSnapshot()
{
    const bool changed = !m_windows.isEmpty() || m_windowCount != 0 || m_tabCount != 0;
    m_sessionWindows.clear();
    m_lastFileSignature.clear();
    m_hasSnapshot = true;
    m_windows.clear();
    m_windowCount = 0;
    m_tabCount = 0;
    if (changed)
        Q_EMIT tabsChanged();
}

void ChromiumTabProvider::rematchWindows()
{
    const QVector<X11WindowInfo> x11Windows = readX11Windows();
    QSet<QString> neededBrowsers;
    for (const X11WindowInfo &window : x11Windows)
        neededBrowsers.insert(window.browserId);

    if (neededBrowsers.isEmpty()) {
        clearSnapshot();
        return;
    }

    QHash<QString, QVector<X11WindowInfo>> x11ByBrowser;
    for (const X11WindowInfo &window : x11Windows)
        x11ByBrowser[window.browserId].append(window);

    QHash<QString, QVector<SessionWindow>> sessionsByBrowser;
    for (const SessionWindow &window : m_sessionWindows)
        sessionsByBrowser[window.browserId].append(window);

    // (browserId, x11 window id) -> session window.
    QHash<QString, SessionWindow> matchedSessions;

    for (auto it = x11ByBrowser.begin(); it != x11ByBrowser.end(); ++it) {
        const QString browserId = it.key();
        QVector<X11WindowInfo> candidates = it.value();
        std::stable_sort(candidates.begin(), candidates.end(),
                         [](const X11WindowInfo &a, const X11WindowInfo &b) {
                             return a.active && !b.active;
                         });

        QVector<SessionWindow> sessions = sessionsByBrowser.value(browserId);
        std::stable_sort(sessions.begin(), sessions.end(),
                         [](const SessionWindow &a, const SessionWindow &b) {
                             return a.active && !b.active;
                         });

        QVector<int> x11ForSession(sessions.size(), -1);
        QVector<bool> x11Used(candidates.size(), false);

        for (int sessionIndex = 0; sessionIndex < sessions.size(); ++sessionIndex) {
            const SessionWindow &session = sessions.at(sessionIndex);
            for (int candidateIndex = 0; candidateIndex < candidates.size(); ++candidateIndex) {
                if (x11Used.at(candidateIndex))
                    continue;
                const QString candidateTitle = matchTitle(candidates.at(candidateIndex).title);
                if (!candidateTitle.isEmpty() && session.matchTitles.contains(candidateTitle)) {
                    x11ForSession[sessionIndex] = candidateIndex;
                    x11Used[candidateIndex] = true;
                    break;
                }
            }
        }

        for (int sessionIndex = 0; sessionIndex < sessions.size(); ++sessionIndex) {
            if (x11ForSession.at(sessionIndex) >= 0)
                continue;
            const SessionWindow &session = sessions.at(sessionIndex);
            for (int candidateIndex = 0; candidateIndex < candidates.size(); ++candidateIndex) {
                if (x11Used.at(candidateIndex))
                    continue;
                const QString candidateTitle = matchTitle(candidates.at(candidateIndex).title);
                bool similar = false;
                for (const QString &title : session.matchTitles) {
                    if (titlesAreSimilar(candidateTitle, title)) {
                        similar = true;
                        break;
                    }
                }
                if (similar) {
                    x11ForSession[sessionIndex] = candidateIndex;
                    x11Used[candidateIndex] = true;
                    break;
                }
            }
        }

        int fallbackSession = 0;
        for (int candidateIndex = 0; candidateIndex < candidates.size(); ++candidateIndex) {
            if (x11Used.at(candidateIndex))
                continue;
            while (fallbackSession < sessions.size()
                   && x11ForSession.at(fallbackSession) >= 0) {
                ++fallbackSession;
            }
            if (fallbackSession >= sessions.size())
                break;
            x11ForSession[fallbackSession] = candidateIndex;
            x11Used[candidateIndex] = true;
            ++fallbackSession;
        }

        for (int sessionIndex = 0; sessionIndex < sessions.size(); ++sessionIndex) {
            const int candidateIndex = x11ForSession.at(sessionIndex);
            if (candidateIndex < 0)
                continue;
            const quint64 x11Id = candidates.at(candidateIndex).id;
            matchedSessions.insert(QStringLiteral("%1:%2").arg(browserId).arg(x11Id),
                                   sessions.at(sessionIndex));
        }
    }

    QVariantList nextWindows;
    int nextTabCount = 0;
    if (m_windowTracker) {
        for (const X11WindowInfo &x11 : x11Windows) {
            const QString key = QStringLiteral("%1:%2").arg(x11.browserId).arg(x11.id);
            auto matched = matchedSessions.constFind(key);
            if (matched == matchedSessions.constEnd())
                continue;
            const SessionWindow &session = matched.value();
            if (session.tabs.isEmpty())
                continue;

            QVariantList tabs;
            tabs.reserve(session.tabs.size());
            for (const ChromeTabInfo &tab : session.tabs) {
                QVariantMap tabMap;
                tabMap.insert(QStringLiteral("id"), QVariant::fromValue<qulonglong>(tab.id));
                tabMap.insert(QStringLiteral("title"), tab.title);
                tabMap.insert(QStringLiteral("visualIndex"), tab.visualIndex);
                tabMap.insert(QStringLiteral("selected"), tab.selected);
                tabMap.insert(QStringLiteral("pinned"), tab.pinned);
                tabs.append(tabMap);
            }

            QVariantMap windowMap;
            windowMap.insert(QStringLiteral("x11WindowId"),
                             QVariant::fromValue<qulonglong>(x11.id));
            windowMap.insert(QStringLiteral("sessionWindowId"),
                             QVariant::fromValue<qulonglong>(session.id));
            windowMap.insert(QStringLiteral("browserId"), session.browserId);
            windowMap.insert(QStringLiteral("appName"), session.appName);
            windowMap.insert(QStringLiteral("title"), session.title);
            windowMap.insert(QStringLiteral("selectedTabId"),
                             QVariant::fromValue<qulonglong>(session.selectedTabId));
            windowMap.insert(QStringLiteral("windowType"), session.type);
            windowMap.insert(QStringLiteral("tabCount"), tabs.size());
            windowMap.insert(QStringLiteral("tabs"), tabs);
            nextWindows.append(windowMap);
            nextTabCount += tabs.size();
        }
    }

    const int nextWindowCount = nextWindows.size();
    if (nextWindows != m_windows || nextWindowCount != m_windowCount
        || nextTabCount != m_tabCount) {
        m_windows = nextWindows;
        m_windowCount = nextWindowCount;
        m_tabCount = nextTabCount;
        Q_EMIT tabsChanged();
    }
}

void ChromiumTabProvider::refresh()
{
    const QVector<X11WindowInfo> x11Windows = readX11Windows();
    QSet<QString> neededBrowsers;
    for (const X11WindowInfo &window : x11Windows)
        neededBrowsers.insert(window.browserId);

    if (neededBrowsers.isEmpty()) {
        if (!m_hasSnapshot || !m_windows.isEmpty())
            clearSnapshot();
        return;
    }

    const QVector<SessionFile> files = discoverSessionFiles(neededBrowsers);
    if (files.isEmpty()) {
        clearSnapshot();
        return;
    }

    QVector<QString> paths;
    paths.reserve(files.size());
    for (const SessionFile &file : files)
        paths.append(file.path);
    const QStringList signature = fileSignature(paths);
    if (m_hasSnapshot && !signature.isEmpty() && signature == m_lastFileSignature) {
        rematchWindows();
        return;
    }

    loadSessionFiles(files);
}

bool ChromiumTabProvider::activateTab(qulonglong x11WindowId, qulonglong tabId)
{
    if (!m_windowTracker || x11WindowId == 0)
        return false;

    clearPendingTabSwitch();
    if (m_shortcutInjector)
        m_shortcutInjector->cancel();

    int targetIndex = -1;
    int targetCount = 0;
    bool targetSelected = false;

    const auto resolveTarget = [&]() {
        targetIndex = -1;
        targetCount = 0;
        targetSelected = false;
        for (const QVariant &entry : m_windows) {
            const QVariantMap window = entry.toMap();
            if (window.value(QStringLiteral("x11WindowId")).toULongLong() != x11WindowId)
                continue;

            const QVariantList tabs = window.value(QStringLiteral("tabs")).toList();
            for (int i = 0; i < tabs.size(); ++i) {
                const QVariantMap tab = tabs.at(i).toMap();
                if (tab.value(QStringLiteral("id")).toULongLong() != tabId)
                    continue;
                targetIndex = i;
                targetCount = tabs.size();
                targetSelected = tab.value(QStringLiteral("selected")).toBool();
                return true;
            }
            return false;
        }
        return false;
    };

    if (!resolveTarget()) {
        refresh();
        if (!resolveTarget()) {
            m_windowTracker->activateWindow(x11WindowId);
            return false;
        }
    }

    if (targetSelected)
        return m_windowTracker->activateWindow(x11WindowId);

    const QVector<ChromeTabKeyStep> plan = planChromeTabSwitch(targetIndex, targetCount);
    if (plan.isEmpty()) {
        m_windowTracker->activateWindow(x11WindowId);
        return false;
    }

    if (!m_windowTracker->activateWindow(x11WindowId))
        return false;

    m_pendingX11WindowId = x11WindowId;
    m_pendingShortcutPlan = plan;
    m_activationWaitTimer.start();
    m_activationSettleTimer.invalidate();
    m_activationRetried = false;
    m_tabSwitchTimer.start();
    return true;
}

void ChromiumTabProvider::pollPendingTabSwitch()
{
    if (!m_windowTracker || m_pendingX11WindowId == 0) {
        clearPendingTabSwitch();
        return;
    }

    const qulonglong activeWindowId = m_windowTracker->currentActiveWindowId();
    if (activeWindowId != m_pendingX11WindowId) {
        m_activationSettleTimer.invalidate();
        if (!m_activationRetried && m_activationWaitTimer.elapsed() >= 350) {
            m_activationRetried = true;
            m_windowTracker->activateWindow(m_pendingX11WindowId);
        }
        if (m_activationWaitTimer.elapsed() >= 2000)
            clearPendingTabSwitch();
        return;
    }

    if (!m_activationSettleTimer.isValid())
        m_activationSettleTimer.start();
    // Let the window manager finish focus transfer and let the popup close
    // before sending shortcuts to Chrome.
    if (m_activationSettleTimer.elapsed() < 120)
        return;

    const QVector<ChromeTabKeyStep> plan = m_pendingShortcutPlan;
    clearPendingTabSwitch();

    if (!m_shortcutInjector || !m_shortcutInjector->start(plan)) {
        static bool warned = false;
        if (!warned) {
            warned = true;
            qWarning() << "ChromiumTabProvider: XTEST is unavailable; "
                          "clicking a Chrome tab can only focus its window";
        }
    }
}

void ChromiumTabProvider::clearPendingTabSwitch()
{
    m_tabSwitchTimer.stop();
    m_activationWaitTimer.invalidate();
    m_activationSettleTimer.invalidate();
    m_pendingX11WindowId = 0;
    m_pendingShortcutPlan.clear();
    m_activationRetried = false;
}
