// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#include "x11windowtracker.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QLocale>
#include <QPixmap>
#include <QProcess>
#include <QStandardPaths>
#include <QWindow>
#include <QRegion>
#include <QRect>
#include <QStringList>
#include <QTextStream>
#include <QtGui/qguiapplication_platform.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace {

constexpr xcb_atom_t kNoAtom = XCB_ATOM_NONE;
constexpr uint32_t kMaxIconPixels = 2048U * 2048U;

QString capitalizeWords(QString value)
{
    value.replace(QLatin1Char('-'), QLatin1Char(' '));
    value.replace(QLatin1Char('_'), QLatin1Char(' '));
    value = value.simplified();
    const QStringList parts = value.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    QStringList out;
    out.reserve(parts.size());
    for (QString part : parts) {
        if (part.isEmpty())
            continue;
        part[0] = part.at(0).toUpper();
        out.append(part);
    }
    return out.join(QLatin1Char(' '));
}

QString decodeTextProperty(const QByteArray &bytes, xcb_atom_t actualType, xcb_atom_t utf8Atom)
{
    QByteArray data = bytes;
    while (data.endsWith('\0'))
        data.chop(1);
    if (actualType == utf8Atom)
        return QString::fromUtf8(data);
    const QString utf8 = QString::fromUtf8(data);
    if (!utf8.contains(QChar::ReplacementCharacter))
        return utf8;
    return QString::fromLocal8Bit(data);
}

} // namespace

X11WindowTracker::X11WindowTracker(QObject *parent)
    : WindowTracker(parent)
{
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(70);
    m_pollTimer.setInterval(1000);
    connect(&m_refreshTimer, &QTimer::timeout, this, &X11WindowTracker::refresh);
    connect(&m_pollTimer, &QTimer::timeout, this, [this]() {
        if (!m_connection)
            return;
        if (m_activeWindowId != XCB_WINDOW_NONE)
            m_dirtyWindows.insert(m_activeWindowId);
        ++m_pollCount;
        if (m_pollCount >= 12) {
            m_pollCount = 0;
            m_allDirty = true;
        }
        refresh();
    });
}

X11WindowTracker::~X11WindowTracker()
{
    m_refreshTimer.stop();
    m_pollTimer.stop();
    if (m_filterInstalled && qApp)
        qApp->removeNativeEventFilter(this);
    if (m_ownedConnection && m_connection) {
        xcb_disconnect(m_connection);
        m_connection = nullptr;
    }
}

void X11WindowTracker::start()
{
    initializeX11();
    if (m_connection && !m_pollTimer.isActive())
        m_pollTimer.start();
    if (m_connection)
        refresh();
}

void X11WindowTracker::initializeX11()
{
    if (m_connection)
        return;

    QGuiApplication *guiApp = qobject_cast<QGuiApplication *>(QCoreApplication::instance());
    if (!guiApp)
        return;

    if (auto *x11 = guiApp->nativeInterface<QNativeInterface::QX11Application>())
        m_connection = x11->connection();

    if (!m_connection) {
        int screen = 0;
        m_connection = xcb_connect(nullptr, &screen);
        if (m_connection && xcb_connection_has_error(m_connection)) {
            xcb_disconnect(m_connection);
            m_connection = nullptr;
        } else {
            m_ownedConnection = true;
        }
    }

    if (!m_connection) {
        qWarning() << "X11WindowTracker: X11 connection is unavailable";
        return;
    }

    const xcb_setup_t *setup = xcb_get_setup(m_connection);
    xcb_screen_iterator_t iter = xcb_setup_roots_iterator(setup);
    if (!iter.rem) {
        qWarning() << "X11WindowTracker: X11 root screen is unavailable";
        if (m_ownedConnection) {
            xcb_disconnect(m_connection);
            m_connection = nullptr;
            m_ownedConnection = false;
        }
        return;
    }
    m_root = iter.data->root;

    m_atomActiveWindow = atom("_NET_ACTIVE_WINDOW");
    m_atomClientList = atom("_NET_CLIENT_LIST");
    m_atomClientListStacking = atom("_NET_CLIENT_LIST_STACKING");
    m_atomWmName = atom("_NET_WM_NAME");
    m_atomWmClass = atom("WM_CLASS");
    m_atomWmPid = atom("_NET_WM_PID");
    m_atomWmState = atom("_NET_WM_STATE");
    m_atomWmIcon = atom("_NET_WM_ICON");
    m_atomWmWindowType = atom("_NET_WM_WINDOW_TYPE");
    m_atomUtf8String = atom("UTF8_STRING");
    m_atomCloseWindow = atom("_NET_CLOSE_WINDOW");
    m_atomWmChangeState = atom("WM_CHANGE_STATE");
    m_atomMaximizedVert = atom("_NET_WM_STATE_MAXIMIZED_VERT");
    m_atomMaximizedHorz = atom("_NET_WM_STATE_MAXIMIZED_HORZ");
    m_atomHidden = atom("_NET_WM_STATE_HIDDEN");
    m_atomDemandsAttention = atom("_NET_WM_STATE_DEMANDS_ATTENTION");
    m_atomSkipTaskbar = atom("_NET_WM_STATE_SKIP_TASKBAR");
    m_atomSkipPager = atom("_NET_WM_STATE_SKIP_PAGER");
    m_atomBlurBehindRegion = atom("_KDE_NET_WM_BLUR_BEHIND_REGION");

    m_skippedTypes.clear();
    for (const char *name : {
             "_NET_WM_WINDOW_TYPE_DESKTOP",
             "_NET_WM_WINDOW_TYPE_DOCK",
             "_NET_WM_WINDOW_TYPE_TOOLBAR",
             "_NET_WM_WINDOW_TYPE_MENU",
             "_NET_WM_WINDOW_TYPE_UTILITY",
             "_NET_WM_WINDOW_TYPE_SPLASH",
             "_NET_WM_WINDOW_TYPE_NOTIFICATION",
             "_NET_WM_WINDOW_TYPE_POPUP_MENU",
             "_NET_WM_WINDOW_TYPE_DND",
             "_NET_WM_WINDOW_TYPE_TOOLTIP",
             "_NET_WM_WINDOW_TYPE_COMBO",
         }) {
        const xcb_atom_t a = atom(name);
        if (a != kNoAtom)
            m_skippedTypes.insert(a);
    }

    if (qApp) {
        qApp->installNativeEventFilter(this);
        m_filterInstalled = true;
    }
    Q_EMIT availableChanged();
}

xcb_atom_t X11WindowTracker::atom(const char *name)
{
    if (!m_connection || !name || !*name)
        return XCB_ATOM_NONE;

    const QByteArray key(name);
    const auto found = m_atoms.constFind(key);
    if (found != m_atoms.constEnd() && found.value() != XCB_ATOM_NONE)
        return found.value();

    xcb_intern_atom_cookie_t cookie = xcb_intern_atom(m_connection, false,
                                                       static_cast<uint16_t>(key.size()),
                                                       key.constData());
    xcb_intern_atom_reply_t *reply = xcb_intern_atom_reply(m_connection, cookie, nullptr);
    xcb_atom_t result = XCB_ATOM_NONE;
    if (reply) {
        result = reply->atom;
        free(reply);
    }
    m_atoms.insert(key, result);
    return result;
}

QString X11WindowTracker::propertyText(xcb_window_t window, xcb_atom_t property) const
{
    if (!m_connection || !window || property == kNoAtom)
        return {};

    const uint32_t maxWords = std::numeric_limits<uint32_t>::max() / 4U;
    xcb_get_property_cookie_t cookie = xcb_get_property(m_connection, false, window,
                                                         property, XCB_ATOM_ANY, 0, maxWords);
    xcb_get_property_reply_t *reply = xcb_get_property_reply(m_connection, cookie, nullptr);
    if (!reply)
        return {};
    if (reply->format != 8 || reply->type == XCB_ATOM_NONE) {
        free(reply);
        return {};
    }
    const int length = xcb_get_property_value_length(reply);
    const QByteArray bytes(static_cast<const char *>(xcb_get_property_value(reply)), length);
    const xcb_atom_t actualType = reply->type;
    free(reply);
    return decodeTextProperty(bytes, actualType, m_atomUtf8String);
}

QByteArray X11WindowTracker::propertyBytes(xcb_window_t window, xcb_atom_t property) const
{
    if (!m_connection || !window || property == kNoAtom)
        return {};
    const uint32_t maxWords = std::numeric_limits<uint32_t>::max() / 4U;
    xcb_get_property_cookie_t cookie = xcb_get_property(m_connection, false, window,
                                                         property, XCB_ATOM_ANY, 0, maxWords);
    xcb_get_property_reply_t *reply = xcb_get_property_reply(m_connection, cookie, nullptr);
    if (!reply)
        return {};
    if (reply->format != 8 || reply->type == XCB_ATOM_NONE) {
        free(reply);
        return {};
    }
    const int length = xcb_get_property_value_length(reply);
    QByteArray result(static_cast<const char *>(xcb_get_property_value(reply)), length);
    free(reply);
    return result;
}

uint32_t X11WindowTracker::propertyUint32(xcb_window_t window, xcb_atom_t property) const
{
    if (!m_connection || !window || property == kNoAtom)
        return 0;
    // _NET_ACTIVE_WINDOW is a WINDOW property while _NET_WM_PID is CARDINAL.
    // Ask for any property type so both 32-bit integer properties can be read.
    xcb_get_property_cookie_t cookie = xcb_get_property(m_connection, false, window,
                                                         property,
                                                         XCB_GET_PROPERTY_TYPE_ANY, 0, 1);
    xcb_get_property_reply_t *reply = xcb_get_property_reply(m_connection, cookie, nullptr);
    if (!reply)
        return 0;
    uint32_t value = 0;
    if (reply->format == 32 && reply->type != XCB_ATOM_NONE
        && xcb_get_property_value_length(reply) >= 4) {
        std::memcpy(&value, xcb_get_property_value(reply), sizeof(value));
    }
    free(reply);
    return value;
}

QVector<xcb_atom_t> X11WindowTracker::propertyAtoms(xcb_window_t window, xcb_atom_t property) const
{
    QVector<xcb_atom_t> result;
    if (!m_connection || !window || property == kNoAtom)
        return result;
    const uint32_t maxWords = std::numeric_limits<uint32_t>::max() / 4U;
    xcb_get_property_cookie_t cookie = xcb_get_property(m_connection, false, window,
                                                         property, XCB_ATOM_ATOM, 0, maxWords);
    xcb_get_property_reply_t *reply = xcb_get_property_reply(m_connection, cookie, nullptr);
    if (!reply)
        return result;
    if (reply->format == 32 && reply->type != XCB_ATOM_NONE) {
        const int count = xcb_get_property_value_length(reply) / 4;
        const uint32_t *values = static_cast<const uint32_t *>(xcb_get_property_value(reply));
        result.reserve(count);
        for (int i = 0; i < count; ++i) {
            xcb_atom_t a = XCB_ATOM_NONE;
            std::memcpy(&a, values + i, sizeof(a));
            result.append(a);
        }
    }
    free(reply);
    return result;
}

QVector<xcb_window_t> X11WindowTracker::windowList() const
{
    QVector<xcb_window_t> result;
    if (!m_connection || m_root == XCB_WINDOW_NONE)
        return result;

    auto readList = [this](xcb_atom_t property, bool reverse) {
        QVector<xcb_window_t> windows;
        if (property == kNoAtom)
            return windows;
        xcb_get_property_cookie_t cookie = xcb_get_property(m_connection, false, m_root,
                                                             property, XCB_ATOM_WINDOW, 0,
                                                             std::numeric_limits<uint32_t>::max() / 4U);
        xcb_get_property_reply_t *reply = xcb_get_property_reply(m_connection, cookie, nullptr);
        if (!reply)
            return windows;
        if (reply->format == 32 && reply->type != XCB_ATOM_NONE) {
            const int count = xcb_get_property_value_length(reply) / 4;
            windows.reserve(count);
            const uint32_t *values = static_cast<const uint32_t *>(xcb_get_property_value(reply));
            for (int i = 0; i < count; ++i) {
                xcb_window_t w = XCB_WINDOW_NONE;
                std::memcpy(&w, values + i, sizeof(w));
                windows.append(w);
            }
        }
        free(reply);
        if (reverse)
            std::reverse(windows.begin(), windows.end());
        return windows;
    };

    QVector<xcb_window_t> windows = readList(m_atomClientListStacking, true);
    if (windows.isEmpty())
        windows = readList(m_atomClientList, true);

    QSet<xcb_window_t> seen;
    for (xcb_window_t window : windows) {
        if (window == XCB_WINDOW_NONE || window == m_root || seen.contains(window))
            continue;
        seen.insert(window);
        result.append(window);
    }
    return result;
}

xcb_window_t X11WindowTracker::activeWindowId() const
{
    if (!m_connection || m_root == XCB_WINDOW_NONE || m_atomActiveWindow == kNoAtom)
        return XCB_WINDOW_NONE;
    return static_cast<xcb_window_t>(propertyUint32(m_root, m_atomActiveWindow));
}

qulonglong X11WindowTracker::currentActiveWindowId() const
{
    return static_cast<qulonglong>(activeWindowId());
}

bool X11WindowTracker::setWindowBlur(QObject *windowObject, bool enabled, int radius)
{
    if (!m_connection || m_atomBlurBehindRegion == kNoAtom)
        return false;

    QWindow *window = qobject_cast<QWindow *>(windowObject);
    if (!window)
        return false;

    const WId nativeId = window->winId();
    if (!nativeId)
        return false;
    const xcb_window_t xid = static_cast<xcb_window_t>(nativeId);

    if (!enabled) {
        xcb_delete_property(m_connection, xid, m_atomBlurBehindRegion);
        xcb_flush(m_connection);
        return true;
    }

    const qreal dpr = qMax<qreal>(1.0, window->devicePixelRatio());
    const int width = qMax(1, qRound(window->width() * dpr));
    const int height = qMax(1, qRound(window->height() * dpr));
    const int cornerRadius = qBound(0, qRound(qMax(0, radius) * dpr),
                                    qMin(width, height) / 2);

    QRegion region;
    if (cornerRadius <= 0) {
        region = QRegion(0, 0, width, height);
    } else {
        const qreal radiusSquared = static_cast<qreal>(cornerRadius) * cornerRadius;
        for (int y = 0; y < cornerRadius; ++y) {
            const qreal dy = cornerRadius - (y + 0.5);
            const int inset = qMax(0, qRound(
                cornerRadius - std::sqrt(qMax<qreal>(0.0, radiusSquared - dy * dy))));
            const QRect strip(inset, y, qMax(1, width - inset * 2), 1);
            region += strip;
            region += strip.translated(0, height - 1 - y * 2);
        }
        region += QRect(0, cornerRadius, width,
                        qMax(1, height - cornerRadius * 2));
    }

    QVector<uint32_t> values;
    for (const QRect &rect : region) {
        if (rect.isEmpty())
            continue;
        values.append(static_cast<uint32_t>(rect.x()));
        values.append(static_cast<uint32_t>(rect.y()));
        values.append(static_cast<uint32_t>(rect.width()));
        values.append(static_cast<uint32_t>(rect.height()));
    }
    if (values.isEmpty())
        return false;

    xcb_change_property(m_connection, XCB_PROP_MODE_REPLACE, xid,
                        m_atomBlurBehindRegion, XCB_ATOM_CARDINAL, 32,
                        static_cast<uint32_t>(values.size()), values.constData());
    xcb_flush(m_connection);
    return true;
}

int X11WindowTracker::windowPid(xcb_window_t window) const
{
    return static_cast<int>(propertyUint32(window, m_atomWmPid));
}

QImage X11WindowTracker::imageFromCardinalProperty(xcb_window_t window, xcb_atom_t property) const
{
    if (!m_connection || !window || property == kNoAtom)
        return {};
    xcb_get_property_cookie_t cookie = xcb_get_property(m_connection, false, window,
                                                         property, XCB_ATOM_CARDINAL, 0,
                                                         std::numeric_limits<uint32_t>::max() / 4U);
    xcb_get_property_reply_t *reply = xcb_get_property_reply(m_connection, cookie, nullptr);
    if (!reply)
        return {};
    if (reply->format != 32 || reply->type == XCB_ATOM_NONE) {
        free(reply);
        return {};
    }

    const int byteLength = xcb_get_property_value_length(reply);
    const int valueCount = byteLength / static_cast<int>(sizeof(uint32_t));
    const auto *raw = static_cast<const uint8_t *>(xcb_get_property_value(reply));

    QImage best;
    int bestDistance = std::numeric_limits<int>::max();
    int bestSize = 0;
    int offset = 0;
    while (offset + 2 <= valueCount) {
        uint32_t width = 0;
        uint32_t height = 0;
        std::memcpy(&width, raw + offset * 4, 4);
        std::memcpy(&height, raw + (offset + 1) * 4, 4);
        offset += 2;
        const quint64 pixelCount = static_cast<quint64>(width) * height;
        if (width == 0 || height == 0 || pixelCount == 0
            || pixelCount > kMaxIconPixels || offset + static_cast<qint64>(pixelCount) > valueCount) {
            break;
        }
        const int size = static_cast<int>(std::max(width, height));
        const int distance = size >= 32 ? std::abs(size - 64) : (64 - size) + 32;
        if (distance < bestDistance) {
            QImage candidate(static_cast<int>(width), static_cast<int>(height), QImage::Format_ARGB32);
            if (!candidate.isNull()) {
                bool hasAlpha = false;
                bool hasColor = false;
                for (uint32_t y = 0; y < height; ++y) {
                    auto *line = reinterpret_cast<QRgb *>(candidate.scanLine(static_cast<int>(y)));
                    for (uint32_t x = 0; x < width; ++x) {
                        uint32_t pixel = 0;
                        std::memcpy(&pixel, raw + (offset + y * width + x) * 4, 4);
                        line[x] = pixel;
                        hasAlpha = hasAlpha || ((pixel >> 24) != 0);
                        hasColor = hasColor || ((pixel & 0x00ffffffU) != 0);
                    }
                }
                if (!hasAlpha && hasColor) {
                    for (uint32_t y = 0; y < height; ++y) {
                        auto *line = reinterpret_cast<QRgb *>(candidate.scanLine(static_cast<int>(y)));
                        for (uint32_t x = 0; x < width; ++x)
                            line[x] |= 0xff000000U;
                    }
                }
                best = candidate;
                bestDistance = distance;
                bestSize = size;
            }
        }
        offset += static_cast<int>(pixelCount);
    }
    free(reply);

    if (best.isNull())
        return {};
    if (bestSize > 64) {
        best = best.scaled(48, 48, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    return best;
}

QImage X11WindowTracker::windowIcon(xcb_window_t window) const
{
    return imageFromCardinalProperty(window, m_atomWmIcon);
}

QString X11WindowTracker::imageToDataUrl(const QImage &image) const
{
    if (image.isNull())
        return {};
    QImage normalized = image.convertToFormat(QImage::Format_ARGB32);
    QByteArray encoded;
    QBuffer buffer(&encoded);
    buffer.open(QIODevice::WriteOnly);
    if (!normalized.save(&buffer, "PNG"))
        return {};
    return QStringLiteral("data:image/png;base64,")
        + QString::fromLatin1(encoded.toBase64());
}

QString X11WindowTracker::iconDataForTheme(const QString &iconName)
{
    if (iconName.isEmpty())
        return {};

    const QString cacheKey = QStringLiteral("theme:") + iconName;
    const auto cached = m_iconCache.constFind(cacheKey);
    if (cached != m_iconCache.constEnd())
        return cached.value();

    QImage image;
    const QFileInfo info(iconName);
    if (info.isAbsolute()) {
        image.load(iconName);
    } else {
        const QStringList candidates = {
            iconName,
            iconName + QStringLiteral(".png"),
            iconName + QStringLiteral(".svg"),
        };
        for (const QString &candidate : candidates) {
            const QFileInfo candidateInfo(candidate);
            if (candidateInfo.isAbsolute() && candidateInfo.isFile()) {
                image.load(candidate);
                break;
            }
        }
        if (image.isNull()) {
            const QIcon icon = QIcon::fromTheme(iconName);
            if (!icon.isNull()) {
                const QPixmap pixmap = icon.pixmap(32, 32);
                if (!pixmap.isNull())
                    image = pixmap.toImage();
            }
        }
    }

    if (!image.isNull() && std::max(image.width(), image.height()) > 64) {
        image = image.scaled(48, 48, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    const QString data = imageToDataUrl(image);
    m_iconCache.insert(cacheKey, data);
    return data;
}

QString X11WindowTracker::iconDataForWindow(xcb_window_t window, const QString &wmClass,
                                            const QString &iconName, const QString &appName)
{
    const QString windowKey = QStringLiteral("window:") + QString::number(window);
    const auto cachedWindow = m_iconCache.constFind(windowKey);
    if (cachedWindow != m_iconCache.constEnd())
        return cachedWindow.value();

    QString data = imageToDataUrl(windowIcon(window));
    if (data.isEmpty()) {
        const QStringList candidates = {
            iconName,
            wmClass,
            wmClass.toLower(),
            appName,
        };
        for (const QString &candidate : candidates) {
            if (candidate.trimmed().isEmpty())
                continue;
            data = iconDataForTheme(candidate);
            if (!data.isEmpty())
                break;
        }
    }
    m_iconCache.insert(windowKey, data);
    return data;
}

void X11WindowTracker::loadDesktopEntries() const
{
    if (m_desktopEntriesLoaded)
        return;
    m_desktopEntriesLoaded = true;
    m_desktopEntries.clear();

    const QString localeName = QLocale::system().name();
    const QString language = localeName.section(QLatin1Char('_'), 0, 0);
    QStringList directories = QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation);
    directories.removeDuplicates();

    QSet<QString> seenIds;
    for (const QString &directoryPath : directories) {
        QDir directory(directoryPath);
        if (!directory.exists())
            continue;
        const QFileInfoList files = directory.entryInfoList({QStringLiteral("*.desktop")},
                                                             QDir::Files | QDir::Readable,
                                                             QDir::Name);
        for (const QFileInfo &info : files) {
            const QString desktopId = info.completeBaseName();
            if (desktopId.isEmpty() || seenIds.contains(desktopId))
                continue;
            seenIds.insert(desktopId);

            QFile file(info.absoluteFilePath());
            if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
                continue;
            QTextStream stream(&file);
            stream.setEncoding(QStringConverter::Utf8);

            bool inDesktopEntry = false;
            bool hidden = false;
            QString type;
            QString name;
            QString localizedName;
            QString languageName;
            QString icon;
            QString startupWmClass;
            QString exec;

            while (!stream.atEnd()) {
                const QString line = stream.readLine().trimmed();
                if (line.startsWith(QLatin1Char('[')) && line.endsWith(QLatin1Char(']'))) {
                    inDesktopEntry = line == QStringLiteral("[Desktop Entry]");
                    continue;
                }
                if (!inDesktopEntry || line.isEmpty() || line.startsWith(QLatin1Char('#')))
                    continue;
                const int equals = line.indexOf(QLatin1Char('='));
                if (equals <= 0)
                    continue;
                const QString key = line.left(equals).trimmed();
                const QString value = line.mid(equals + 1).trimmed();
                if (key == QStringLiteral("Type"))
                    type = value;
                else if (key == QStringLiteral("Hidden"))
                    hidden = value.compare(QStringLiteral("true"), Qt::CaseInsensitive) == 0;
                else if (key == QStringLiteral("Name"))
                    name = value;
                else if (key == QStringLiteral("Name[") + localeName + QLatin1Char(']'))
                    localizedName = value;
                else if (key == QStringLiteral("Name[") + language + QLatin1Char(']'))
                    languageName = value;
                else if (key == QStringLiteral("Icon"))
                    icon = value;
                else if (key == QStringLiteral("StartupWMClass"))
                    startupWmClass = value;
                else if (key == QStringLiteral("Exec"))
                    exec = value;
            }
            file.close();

            if (hidden || (!type.isEmpty() && type != QStringLiteral("Application")))
                continue;

            DesktopApp entry;
            entry.desktopId = desktopId;
            entry.name = !localizedName.isEmpty() ? localizedName
                        : !languageName.isEmpty() ? languageName : name;
            if (entry.name.isEmpty())
                entry.name = desktopId;
            entry.icon = icon;
            entry.startupWmClass = startupWmClass;

            const QStringList tokens = QProcess::splitCommand(exec);
            for (const QString &token : tokens) {
                if (token.startsWith(QLatin1Char('%')) || token.startsWith(QLatin1Char('-'))
                    || token.contains(QLatin1Char('='))) {
                    continue;
                }
                const QString base = QFileInfo(token).fileName();
                if (!base.isEmpty()) {
                    entry.execBase = base;
                    break;
                }
            }
            m_desktopEntries.append(entry);
        }
    }
}

const X11WindowTracker::DesktopApp *X11WindowTracker::resolveDesktopApp(const QString &wmClass,
                                                                        const QString &wmInstance,
                                                                        int pid,
                                                                        QString *displayName,
                                                                        QString *iconName) const
{
    loadDesktopEntries();

    QString processName;
    if (pid > 0) {
        const QFileInfo exeInfo(QStringLiteral("/proc/%1/exe").arg(pid));
        processName = QFileInfo(exeInfo.symLinkTarget()).fileName();
    }

    const X11WindowTracker::DesktopApp *best = nullptr;
    int bestScore = 0;
    for (const DesktopApp &entry : m_desktopEntries) {
        int score = 0;
        if (!entry.startupWmClass.isEmpty() && !wmClass.isEmpty()
            && entry.startupWmClass.compare(wmClass, Qt::CaseInsensitive) == 0) {
            score = 120;
        } else if (!entry.startupWmClass.isEmpty() && !wmInstance.isEmpty()
                   && entry.startupWmClass.compare(wmInstance, Qt::CaseInsensitive) == 0) {
            score = 105;
        } else if (!entry.desktopId.isEmpty() && !wmClass.isEmpty()
                   && entry.desktopId.compare(wmClass, Qt::CaseInsensitive) == 0) {
            score = 100;
        } else if (!entry.execBase.isEmpty() && !processName.isEmpty()
                   && entry.execBase.compare(processName, Qt::CaseInsensitive) == 0) {
            score = 95;
        } else if (!entry.desktopId.isEmpty() && !wmInstance.isEmpty()
                   && entry.desktopId.compare(wmInstance, Qt::CaseInsensitive) == 0) {
            score = 85;
        } else if (!entry.execBase.isEmpty() && !wmClass.isEmpty()
                   && entry.execBase.compare(wmClass, Qt::CaseInsensitive) == 0) {
            score = 75;
        }
        if (score > bestScore) {
            bestScore = score;
            best = &entry;
        }
    }

    if (best) {
        if (displayName)
            *displayName = best->name;
        if (iconName)
            *iconName = best->icon;
        return best;
    }

    if (displayName)
        *displayName = friendlyAppName(wmClass, wmInstance);
    if (iconName)
        *iconName = !wmClass.isEmpty() ? wmClass : wmInstance;
    return nullptr;
}

QString X11WindowTracker::friendlyAppName(const QString &wmClass, const QString &wmInstance)
{
    const QString source = !wmClass.isEmpty() ? wmClass : wmInstance;
    if (source.compare(QStringLiteral("wechat"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("微信");
    if (source.compare(QStringLiteral("qq"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("QQ");
    if (source.contains(QStringLiteral("chrome"), Qt::CaseInsensitive))
        return QStringLiteral("Google Chrome");
    if (source.compare(QStringLiteral("firefox"), Qt::CaseInsensitive) == 0
        || source.contains(QStringLiteral("firefox"), Qt::CaseInsensitive)) {
        return QStringLiteral("Firefox");
    }
    if (source.compare(QStringLiteral("deepin-terminal"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("终端");
    if (source.compare(QStringLiteral("deepin-file-manager"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("文件管理器");
    if (source.isEmpty())
        return QStringLiteral("桌面");
    return capitalizeWords(source);
}

bool X11WindowTracker::isSkippedWindow(xcb_window_t window, const QString &wmClass,
                                       const QString &wmInstance, int pid) const
{
    if (pid > 0 && pid == static_cast<int>(QCoreApplication::applicationPid()))
        return true;
    if (wmClass.contains(QStringLiteral("dde-shell"), Qt::CaseInsensitive)
        || wmInstance.contains(QStringLiteral("dde-shell"), Qt::CaseInsensitive)
        || wmClass.compare(QStringLiteral("org.deepin.dde-shell"), Qt::CaseInsensitive) == 0) {
        return true;
    }

    const QVector<xcb_atom_t> types = propertyAtoms(window, m_atomWmWindowType);
    for (xcb_atom_t type : types) {
        if (m_skippedTypes.contains(type))
            return true;
    }

    const QVector<xcb_atom_t> states = propertyAtoms(window, m_atomWmState);
    for (xcb_atom_t state : states) {
        if (state == m_atomSkipTaskbar || state == m_atomSkipPager)
            return true;
    }
    return false;
}

std::optional<X11WindowTracker::WindowInfo> X11WindowTracker::readWindow(xcb_window_t window,
                                                                        xcb_window_t activeId)
{
    if (!m_connection || window == XCB_WINDOW_NONE || window == m_root)
        return std::nullopt;

    const QByteArray classBytes = propertyBytes(window, m_atomWmClass);
    QStringList classParts = QString::fromLocal8Bit(classBytes).split(QLatin1Char('\0'));
    QString wmInstance = classParts.value(0);
    QString wmClass = classParts.value(1);
    if (wmClass.isEmpty())
        wmClass = wmInstance;

    const int pid = windowPid(window);
    if (isSkippedWindow(window, wmClass, wmInstance, pid))
        return std::nullopt;

    QString title = propertyText(window, m_atomWmName);
    if (title.isEmpty())
        title = propertyText(window, XCB_ATOM_WM_NAME);
    if (title.isEmpty() && wmClass.isEmpty())
        return std::nullopt;

    WindowInfo info;
    info.id = window;
    info.title = title;
    info.wmClass = wmClass;
    info.wmInstance = wmInstance;
    info.pid = pid;
    info.active = window == activeId;

    const QVector<xcb_atom_t> states = propertyAtoms(window, m_atomWmState);
    bool maximizedVert = false;
    bool maximizedHorz = false;
    for (xcb_atom_t state : states) {
        if (state == m_atomHidden)
            info.minimized = true;
        else if (state == m_atomMaximizedVert)
            maximizedVert = true;
        else if (state == m_atomMaximizedHorz)
            maximizedHorz = true;
        else if (state == m_atomDemandsAttention)
            info.demandsAttention = true;
    }
    info.maximized = maximizedVert && maximizedHorz;

    QString iconName;
    resolveDesktopApp(wmClass, wmInstance, pid, &info.appName, &iconName);
    if (info.appName.isEmpty())
        info.appName = friendlyAppName(wmClass, wmInstance);
    info.iconData = iconDataForWindow(window, wmClass, iconName, info.appName);
    return info;
}

QVariantMap X11WindowTracker::windowToVariant(const WindowInfo &info) const
{
    QVariantMap map;
    map.insert(QStringLiteral("id"), QVariant::fromValue<qulonglong>(info.id));
    map.insert(QStringLiteral("title"), info.title);
    map.insert(QStringLiteral("appName"), info.appName);
    map.insert(QStringLiteral("icon"), info.iconData);
    map.insert(QStringLiteral("wmClass"), info.wmClass);
    map.insert(QStringLiteral("pid"), info.pid);
    map.insert(QStringLiteral("minimized"), info.minimized);
    map.insert(QStringLiteral("maximized"), info.maximized);
    map.insert(QStringLiteral("active"), info.active);
    map.insert(QStringLiteral("demandsAttention"), info.demandsAttention);
    return map;
}

bool X11WindowTracker::windowStillListed(xcb_window_t window) const
{
    return windowList().contains(window);
}

void X11WindowTracker::refresh()
{
    if (!m_connection)
        return;
    if (m_refreshing) {
        m_refreshQueued = true;
        return;
    }
    m_refreshing = true;

    const xcb_window_t focused = activeWindowId();
    const QVector<xcb_window_t> ids = windowList();
    const QSet<xcb_window_t> currentSet(ids.cbegin(), ids.cend());

    QVector<WindowInfo> infos;
    infos.reserve(ids.size());
    for (xcb_window_t window : ids) {
        const bool dirty = m_allDirty || m_dirtyWindows.contains(window);
        if (dirty) {
            m_ignoredWindows.remove(window);
            m_windowCache.remove(window);
        }
        if (m_windowCache.contains(window)) {
            WindowInfo info = m_windowCache.value(window);
            info.active = window == focused;
            infos.append(info);
            continue;
        }
        if (!dirty && m_ignoredWindows.contains(window))
            continue;

        std::optional<WindowInfo> info = readWindow(window, focused);
        if (!info) {
            m_ignoredWindows.insert(window);
            continue;
        }
        m_windowCache.insert(window, *info);
        infos.append(*info);
    }

    for (auto it = m_windowCache.begin(); it != m_windowCache.end();) {
        if (!currentSet.contains(it.key()))
            it = m_windowCache.erase(it);
        else
            ++it;
    }
    m_ignoredWindows.intersect(currentSet);

    xcb_window_t newActiveId = XCB_WINDOW_NONE;
    if (focused != XCB_WINDOW_NONE && currentSet.contains(focused))
        newActiveId = focused;
    if ((newActiveId == XCB_WINDOW_NONE || m_ignoredWindows.contains(newActiveId))
        && m_activeWindowId != XCB_WINDOW_NONE && currentSet.contains(m_activeWindowId)
        && !m_ignoredWindows.contains(m_activeWindowId)) {
        newActiveId = m_activeWindowId;
    }
    if ((newActiveId == XCB_WINDOW_NONE || m_ignoredWindows.contains(newActiveId)) && !infos.isEmpty())
        newActiveId = infos.first().id;

    std::stable_sort(infos.begin(), infos.end(), [newActiveId](const WindowInfo &a, const WindowInfo &b) {
        if (a.id == newActiveId)
            return true;
        if (b.id == newActiveId)
            return false;
        return false;
    });

    QVariantList nextWindows;
    nextWindows.reserve(infos.size());
    QVariantMap nextActive;
    for (WindowInfo &info : infos) {
        info.active = info.id == newActiveId;
        if (info.id == newActiveId)
            m_windowCache.insert(info.id, info);
        const QVariantMap variant = windowToVariant(info);
        nextWindows.append(variant);
        if (info.active)
            nextActive = variant;
    }

    m_activeWindowId = newActiveId;
    m_allDirty = false;
    m_dirtyWindows.clear();

    if (nextWindows != m_windows) {
        m_windows = nextWindows;
        Q_EMIT windowsChanged();
    }
    if (nextActive != m_activeWindow) {
        m_activeWindow = nextActive;
        Q_EMIT activeWindowChanged();
    }

    m_refreshing = false;
    if (m_refreshQueued) {
        m_refreshQueued = false;
        scheduleRefresh();
    }
}

bool X11WindowTracker::sendClientMessage(xcb_window_t window, xcb_atom_t type,
                                         const std::array<uint32_t, 5> &data) const
{
    if (!m_connection || !window || type == kNoAtom)
        return false;
    xcb_client_message_event_t event{};
    event.response_type = XCB_CLIENT_MESSAGE;
    event.format = 32;
    event.window = window;
    event.type = type;
    for (int i = 0; i < 5; ++i)
        event.data.data32[i] = data[static_cast<size_t>(i)];
    xcb_send_event(m_connection, false, m_root,
                   XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT | XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY,
                   reinterpret_cast<const char *>(&event));
    xcb_flush(m_connection);
    return true;
}

bool X11WindowTracker::activateWindow(qulonglong windowId)
{
    if (!windowStillListed(static_cast<xcb_window_t>(windowId)))
        return false;
    const bool sent = sendClientMessage(static_cast<xcb_window_t>(windowId), m_atomActiveWindow,
                                        {2U, XCB_CURRENT_TIME, 0U, 0U, 0U});
    if (sent)
        markDirty(static_cast<xcb_window_t>(windowId));
    return sent;
}

bool X11WindowTracker::minimizeWindow(qulonglong windowId)
{
    if (!windowStillListed(static_cast<xcb_window_t>(windowId)))
        return false;
    const bool sent = sendClientMessage(static_cast<xcb_window_t>(windowId), m_atomWmChangeState,
                                        {3U, 0U, 0U, 0U, 0U});
    if (sent)
        markDirty(static_cast<xcb_window_t>(windowId));
    return sent;
}

bool X11WindowTracker::toggleMaximizeWindow(qulonglong windowId)
{
    const xcb_window_t id = static_cast<xcb_window_t>(windowId);
    if (!windowStillListed(id))
        return false;
    bool maximized = false;
    const auto found = m_windowCache.constFind(id);
    if (found != m_windowCache.constEnd())
        maximized = found->maximized;

    const uint32_t action = maximized ? 0U : 1U;
    const bool sent = sendClientMessage(id, m_atomWmState,
                                        {action, m_atomMaximizedVert, m_atomMaximizedHorz, 2U, 0U});
    if (sent)
        markDirty(id);
    return sent;
}

bool X11WindowTracker::closeWindow(qulonglong windowId)
{
    if (!windowStillListed(static_cast<xcb_window_t>(windowId)))
        return false;
    const bool sent = sendClientMessage(static_cast<xcb_window_t>(windowId), m_atomCloseWindow,
                                        {XCB_CURRENT_TIME, 2U, 0U, 0U, 0U});
    if (sent)
        markDirty(static_cast<xcb_window_t>(windowId));
    return sent;
}

void X11WindowTracker::activateActiveWindow()
{
    if (m_activeWindowId != XCB_WINDOW_NONE)
        activateWindow(m_activeWindowId);
}

void X11WindowTracker::minimizeActiveWindow()
{
    if (m_activeWindowId != XCB_WINDOW_NONE)
        minimizeWindow(m_activeWindowId);
}

void X11WindowTracker::toggleMaximizeActiveWindow()
{
    if (m_activeWindowId != XCB_WINDOW_NONE)
        toggleMaximizeWindow(m_activeWindowId);
}

void X11WindowTracker::closeActiveWindow()
{
    if (m_activeWindowId != XCB_WINDOW_NONE)
        closeWindow(m_activeWindowId);
}

void X11WindowTracker::markDirty(xcb_window_t window)
{
    if (window == XCB_WINDOW_NONE)
        return;
    m_dirtyWindows.insert(window);
    m_ignoredWindows.remove(window);
    scheduleRefresh();
}

void X11WindowTracker::scheduleRefresh()
{
    if (m_connection)
        m_refreshTimer.start();
}

bool X11WindowTracker::nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result)
{
    Q_UNUSED(result)
    if (!m_connection || eventType != QByteArrayLiteral("xcb_generic_event_t") || !message)
        return false;

    const auto *event = static_cast<const xcb_generic_event_t *>(message);
    const uint8_t response = event->response_type & ~static_cast<uint8_t>(0x80);
    if (response == XCB_PROPERTY_NOTIFY) {
        const auto *propertyEvent = reinterpret_cast<const xcb_property_notify_event_t *>(event);
        if (propertyEvent->window == m_root) {
            if (propertyEvent->atom == m_atomActiveWindow
                || propertyEvent->atom == m_atomClientList
                || propertyEvent->atom == m_atomClientListStacking) {
                scheduleRefresh();
            }
        } else if (m_windowCache.contains(propertyEvent->window)
                   || m_ignoredWindows.contains(propertyEvent->window)) {
            markDirty(propertyEvent->window);
        }
    } else if (response == XCB_DESTROY_NOTIFY) {
        const auto *destroyEvent = reinterpret_cast<const xcb_destroy_notify_event_t *>(event);
        m_windowCache.remove(destroyEvent->window);
        m_ignoredWindows.remove(destroyEvent->window);
        m_dirtyWindows.remove(destroyEvent->window);
        scheduleRefresh();
    } else if (response == XCB_REPARENT_NOTIFY) {
        const auto *reparentEvent = reinterpret_cast<const xcb_reparent_notify_event_t *>(event);
        markDirty(reparentEvent->window);
    }
    return false;
}
