// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#include "statusnotifierclient.h"

#include <QBuffer>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCall>
#include <QDBusPendingCallWatcher>
#include <QDBusVariant>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QIcon>
#include <QImage>
#include <QMetaType>
#include <QPixmap>
#include <QSet>

#include <algorithm>
#include <functional>
#include <iterator>
#include <limits>
#include <utility>

namespace {

constexpr auto kWatcherService = "org.kde.StatusNotifierWatcher";
constexpr auto kWatcherPath = "/StatusNotifierWatcher";
constexpr auto kWatcherInterface = "org.kde.StatusNotifierWatcher";
constexpr auto kItemInterface = "org.kde.StatusNotifierItem";
constexpr auto kMenuInterface = "com.canonical.dbusmenu";
constexpr auto kPropsInterface = "org.freedesktop.DBus.Properties";

constexpr int kDBusTimeoutMs = 900;
constexpr int kIconRetryDelaysMs[] = {250, 800, 1800, 4000};

QDBusMessage propertiesGetAll(const QString &service, const QString &path,
                              const QString &interface)
{
    QDBusMessage message = QDBusMessage::createMethodCall(service, path,
                                                           QString::fromLatin1(kPropsInterface),
                                                           QStringLiteral("GetAll"));
    message << interface;
    return message;
}

QVariantMap propertyMapFromReply(const QDBusMessage &reply)
{
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty())
        return {};
    const QVariant argument = reply.arguments().constFirst();
    if (argument.metaType() == QMetaType::fromType<QDBusArgument>()) {
        const QDBusArgument dbusArgument = argument.value<QDBusArgument>();
        if (dbusArgument.currentSignature() == QStringLiteral("a{sv}"))
            return qdbus_cast<QVariantMap>(dbusArgument);
    }
    return argument.toMap();
}

QStringList toStringList(const QVariant &value)
{
    if (value.metaType() == QMetaType::fromType<QDBusArgument>()) {
        const QDBusArgument argument = value.value<QDBusArgument>();
        if (argument.currentSignature() == QStringLiteral("as"))
            return qdbus_cast<QStringList>(argument);
    }
    return value.toStringList();
}

QString objectPathFromValue(const QVariant &value)
{
    if (value.metaType() == QMetaType::fromType<QDBusObjectPath>())
        return value.value<QDBusObjectPath>().path();
    if (value.metaType() == QMetaType::fromType<QDBusArgument>()) {
        const QVariant inner = qdbus_cast<QVariant>(value.value<QDBusArgument>());
        if (inner.metaType() == QMetaType::fromType<QDBusObjectPath>())
            return inner.value<QDBusObjectPath>().path();
        return inner.toString();
    }
    return value.toString();
}

bool imageHasVisiblePixels(const QImage &source)
{
    if (source.isNull())
        return false;
    const QImage image = source.format() == QImage::Format_ARGB32
        ? source
        : source.convertToFormat(QImage::Format_ARGB32);
    if (image.isNull())
        return false;
    for (int y = 0; y < image.height(); ++y) {
        const auto *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            if (qAlpha(line[x]) != 0)
                return true;
        }
    }
    return false;
}

QImage imageFromPixmapVariant(const QVariant &value)
{
    if (value.metaType() != QMetaType::fromType<QDBusArgument>())
        return {};
    const QDBusArgument argument = value.value<QDBusArgument>();
    if (argument.currentSignature() != QStringLiteral("a(iiay)"))
        return {};

    argument.beginArray();
    QImage best;
    int bestDistance = std::numeric_limits<int>::max();
    int bestSize = 0;
    while (!argument.atEnd()) {
        argument.beginStructure();
        int width = 0;
        int height = 0;
        QByteArray pixels;
        argument >> width >> height >> pixels;
        argument.endStructure();

        if (width <= 0 || height <= 0 || width > 1024 || height > 1024)
            continue;
        const qint64 expected = static_cast<qint64>(width) * height * 4;
        if (pixels.size() < expected)
            continue;

        const int size = std::max(width, height);
        const int distance = size >= 32 ? std::abs(size - 64) : (64 - size) + 32;
        if (distance >= bestDistance)
            continue;

        QImage image(width, height, QImage::Format_ARGB32);
        if (image.isNull())
            continue;
        for (int y = 0; y < height; ++y) {
            auto *line = reinterpret_cast<QRgb *>(image.scanLine(y));
            for (int x = 0; x < width; ++x) {
                const int offset = (y * width + x) * 4;
                // StatusNotifierItem specifies IconPixmap as network-byte-order
                // ARGB32, i.e. bytes A, R, G, B.
                const auto alpha = static_cast<uchar>(pixels.at(offset));
                const auto red = static_cast<uchar>(pixels.at(offset + 1));
                const auto green = static_cast<uchar>(pixels.at(offset + 2));
                const auto blue = static_cast<uchar>(pixels.at(offset + 3));
                line[x] = qRgba(red, green, blue, alpha);
            }
        }
        // Some tray applications (WeChat, for example) publish transparent
        // placeholder pixmaps while their main window is hidden. Treat those
        // as missing instead of rendering an invisible tray item.
        if (!imageHasVisiblePixels(image))
            continue;
        best = image;
        bestDistance = distance;
        bestSize = size;
    }
    argument.endArray();

    if (!best.isNull() && bestSize > 64)
        best = best.scaled(48, 48, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    return best;
}

QString imageToDataUrl(const QImage &image)
{
    if (image.isNull())
        return {};
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    if (!image.convertToFormat(QImage::Format_ARGB32).save(&buffer, "PNG"))
        return {};
    return QStringLiteral("data:image/png;base64,") + QString::fromLatin1(bytes.toBase64());
}

QString iconFromFileOrTheme(const QString &iconName, const QString &iconThemePath)
{
    if (iconName.isEmpty())
        return {};
    if (QFileInfo(iconName).isAbsolute()) {
        QImage image(iconName);
        return imageToDataUrl(image);
    }

    const QStringList paths = iconThemePath.split(QLatin1Char(':'), Qt::SkipEmptyParts);
    for (const QString &directory : paths) {
        const QDir dir(directory);
        const QStringList files = {
            dir.filePath(iconName),
            dir.filePath(iconName + QStringLiteral(".png")),
            dir.filePath(iconName + QStringLiteral(".svg")),
        };
        for (const QString &file : files) {
            if (!QFileInfo::exists(file))
                continue;
            QImage image(file);
            if (!image.isNull())
                return imageToDataUrl(image);
        }
    }

    const QIcon icon = QIcon::fromTheme(iconName);
    if (!icon.isNull()) {
        const QPixmap pixmap = icon.pixmap(32, 32);
        if (!pixmap.isNull())
            return imageToDataUrl(pixmap.toImage());
    }
    return {};
}

QString knownApplicationIcon(const QString &id, const QString &title)
{
    const QString normalizedId = id.trimmed().toLower();
    const QString normalizedTitle = title.trimmed().toLower();
    const bool isWeChat = normalizedId == QStringLiteral("wechat")
        || normalizedId == QStringLiteral("weixin")
        || normalizedId == QStringLiteral("com.tencent.wechat")
        || normalizedTitle == QStringLiteral("wechat")
        || normalizedTitle == QStringLiteral("weixin")
        || normalizedTitle == QStringLiteral("微信");
    if (!isWeChat)
        return {};

    // WeChat's StatusNotifierItem often starts with an empty IconName and a
    // transparent IconPixmap. Use the application icon as a stable fallback
    // until it publishes real pixels.
    const QStringList themeNames = {
        QStringLiteral("com.tencent.wechat"),
        QStringLiteral("wechat"),
    };
    for (const QString &name : themeNames) {
        const QString data = iconFromFileOrTheme(name, {});
        if (!data.isEmpty())
            return data;
    }

    const QStringList files = {
        QStringLiteral("/opt/apps/com.tencent.wechat/entries/icons/"
                       "hicolor/64x64/apps/com.tencent.wechat.png"),
        QStringLiteral("/opt/apps/com.tencent.wechat/entries/icons/"
                       "hicolor/48x48/apps/com.tencent.wechat.png"),
        QStringLiteral("/usr/share/icons/hicolor/64x64/apps/com.tencent.wechat.png"),
        QStringLiteral("/usr/share/icons/hicolor/48x48/apps/com.tencent.wechat.png"),
        QStringLiteral("/usr/share/icons/bloom/apps/48/wechat.svg"),
        QStringLiteral("/usr/share/icons/vintage/apps/48/wechat.svg"),
    };
    for (const QString &file : files) {
        if (!QFileInfo::exists(file))
            continue;
        const QString data = iconFromFileOrTheme(file, {});
        if (!data.isEmpty())
            return data;
    }
    return {};
}

template<typename Handler>
void watchAsyncCall(QObject *context, const QDBusPendingCall &call, Handler &&handler)
{
    if (call.isError()) {
        handler(call.reply());
        return;
    }
    auto *watcher = new QDBusPendingCallWatcher(call, context);
    QObject::connect(watcher, &QDBusPendingCallWatcher::finished, context,
                     [watcher, handler = std::forward<Handler>(handler)](QDBusPendingCallWatcher *w) {
                         const QDBusMessage reply = w->reply();
                         watcher->deleteLater();
                         handler(reply);
                     });
}

} // namespace

StatusNotifierClient::StatusNotifierClient(QObject *parent)
    : QObject(parent)
{
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(80);
    connect(&m_refreshTimer, &QTimer::timeout, this, &StatusNotifierClient::refresh);

    m_pollTimer.setInterval(7000);
    connect(&m_pollTimer, &QTimer::timeout, this, &StatusNotifierClient::refresh);

    m_iconRetryTimer.setSingleShot(true);
    connect(&m_iconRetryTimer, &QTimer::timeout, this, &StatusNotifierClient::refresh);
}

void StatusNotifierClient::start()
{
    if (m_started)
        return;
    m_started = true;

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (bus.isConnected()) {
        bus.connect(QString::fromLatin1(kWatcherService), QString::fromLatin1(kWatcherPath),
                    QString::fromLatin1(kWatcherInterface),
                    QStringLiteral("StatusNotifierItemRegistered"),
                    this, SLOT(onItemRegistered(QString)));
        bus.connect(QString::fromLatin1(kWatcherService), QString::fromLatin1(kWatcherPath),
                    QString::fromLatin1(kWatcherInterface),
                    QStringLiteral("StatusNotifierItemUnregistered"),
                    this, SLOT(onItemUnregistered(QString)));

        // StatusNotifierItem has no watcher-level update signal. Subscribe to
        // item change signals globally so late icons and titles are picked up
        // immediately instead of waiting for the next poll.
        const QString itemInterface = QString::fromLatin1(kItemInterface);
        bus.connect(QString(), QString(), itemInterface, QStringLiteral("NewIcon"),
                    this, SLOT(onItemChanged()));
        bus.connect(QString(), QString(), itemInterface, QStringLiteral("NewAttentionIcon"),
                    this, SLOT(onItemChanged()));
        bus.connect(QString(), QString(), itemInterface, QStringLiteral("NewOverlayIcon"),
                    this, SLOT(onItemChanged()));
        bus.connect(QString(), QString(), itemInterface, QStringLiteral("NewTitle"),
                    this, SLOT(onItemChanged()));
        bus.connect(QString(), QString(), itemInterface, QStringLiteral("NewStatus"),
                    this, SLOT(onItemStatusChanged(QString)));
    }

    m_pollTimer.start();
    refresh();
}

void StatusNotifierClient::onItemRegistered(const QString &serviceOrPath)
{
    Q_UNUSED(serviceOrPath)
    m_refreshTimer.start();
}

void StatusNotifierClient::onItemUnregistered(const QString &serviceOrPath)
{
    Q_UNUSED(serviceOrPath)
    m_refreshTimer.start();
}

void StatusNotifierClient::onItemChanged()
{
    m_refreshTimer.start();
}

void StatusNotifierClient::onItemStatusChanged(const QString &status)
{
    Q_UNUSED(status)
    m_refreshTimer.start();
}

void StatusNotifierClient::setAvailable(bool available)
{
    if (m_available == available)
        return;
    m_available = available;
    Q_EMIT availableChanged();
}

QString StatusNotifierClient::normalizedItemKey(const QString &entry, QString *service, QString *path)
{
    QString key = entry.trimmed();
    if (key.isEmpty()) {
        if (service)
            service->clear();
        if (path)
            path->clear();
        return {};
    }

    const int slash = key.indexOf(QLatin1Char('/'));
    QString serviceName;
    QString objectPath;
    if (slash > 0) {
        serviceName = key.left(slash);
        objectPath = key.mid(slash);
    } else {
        serviceName = key;
        objectPath = QStringLiteral("/StatusNotifierItem");
    }
    if (objectPath.isEmpty())
        objectPath = QStringLiteral("/StatusNotifierItem");
    if (service)
        *service = serviceName;
    if (path)
        *path = objectPath;
    return serviceName + objectPath;
}

void StatusNotifierClient::refresh()
{
    if (m_listPending)
        return;
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        m_items.clear();
        m_order.clear();
        setAvailable(false);
        rebuildModels();
        return;
    }

    m_listPending = true;
    const QDBusMessage message = propertiesGetAll(QString::fromLatin1(kWatcherService),
                                                   QString::fromLatin1(kWatcherPath),
                                                   QString::fromLatin1(kWatcherInterface));
    watchAsyncCall(this, bus.asyncCall(message, kDBusTimeoutMs),
                   [this](const QDBusMessage &reply) {
        m_listPending = false;
        if (reply.type() != QDBusMessage::ReplyMessage) {
            m_items.clear();
            m_order.clear();
            setAvailable(false);
            rebuildModels();
            return;
        }
        const QVariantMap watcherProperties = propertyMapFromReply(reply);
        if (watcherProperties.isEmpty()) {
            m_items.clear();
            m_order.clear();
            setAvailable(false);
            rebuildModels();
            return;
        }

        setAvailable(true);
        const QStringList registered = toStringList(
            watcherProperties.value(QStringLiteral("RegisteredStatusNotifierItems")));

        QHash<QString, ItemInfo> nextItems;
        QStringList nextOrder;
        for (const QString &entry : registered) {
            QString service;
            QString path;
            const QString key = normalizedItemKey(entry, &service, &path);
            if (key.isEmpty() || nextItems.contains(key))
                continue;
            auto existing = m_items.constFind(key);
            ItemInfo info = existing != m_items.constEnd() ? existing.value() : ItemInfo{};
            info.key = key;
            info.service = service;
            info.path = path;
            nextItems.insert(key, info);
            nextOrder.append(key);
        }

        m_items = nextItems;
        m_order = nextOrder;
        rebuildModels();

        for (const QString &key : std::as_const(m_order)) {
            const auto found = m_items.constFind(key);
            if (found != m_items.constEnd())
                requestItem(found.value());
        }
    });
}

void StatusNotifierClient::requestItem(const ItemInfo &item)
{
    if (item.key.isEmpty() || m_inflightItems.contains(item.key))
        return;
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return;

    m_inflightItems.insert(item.key);
    const QDBusMessage message = propertiesGetAll(item.service, item.path,
                                                   QString::fromLatin1(kItemInterface));
    const QString key = item.key;
    watchAsyncCall(this, bus.asyncCall(message, kDBusTimeoutMs),
                   [this, key](const QDBusMessage &reply) {
        m_inflightItems.remove(key);
        auto found = m_items.find(key);
        if (found == m_items.end())
            return;
        if (reply.type() != QDBusMessage::ReplyMessage) {
            scheduleIconRetry(key);
            return;
        }

        const QVariantMap properties = propertyMapFromReply(reply);
        if (properties.isEmpty()) {
            scheduleIconRetry(key);
            return;
        }

        ItemInfo &current = found.value();
        current.id = properties.value(QStringLiteral("Id")).toString();
        const QString rawTitle = properties.value(QStringLiteral("Title")).toString();
        current.title = friendlyTitle(current.id, rawTitle);
        current.iconName = properties.value(QStringLiteral("IconName")).toString();
        current.iconThemePath = properties.value(QStringLiteral("IconThemePath")).toString();
        current.status = properties.value(QStringLiteral("Status")).toString();
        current.menuPath = objectPathFromValue(properties.value(QStringLiteral("Menu")));
        current.itemIsMenu = properties.value(QStringLiteral("ItemIsMenu")).toBool();
        current.isInputMethod = looksLikeInputMethod(current.id, rawTitle, current.iconName);
        current.iconData = iconForItem(current, properties);
        if (current.iconData.isEmpty())
            scheduleIconRetry(key);
        else
            current.iconRetryCount = 0;
        current.label = deriveInputLabel(current);
        rebuildModels();
    });
}

void StatusNotifierClient::scheduleIconRetry(const QString &key)
{
    auto found = m_items.find(key);
    if (found == m_items.end())
        return;
    ItemInfo &item = found.value();
    constexpr int retryCount = static_cast<int>(std::size(kIconRetryDelaysMs));
    if (item.iconRetryCount >= retryCount)
        return;

    const int delay = kIconRetryDelaysMs[item.iconRetryCount];
    ++item.iconRetryCount;
    if (!m_iconRetryTimer.isActive() || m_iconRetryTimer.remainingTime() > delay)
        m_iconRetryTimer.start(delay);
}

QString StatusNotifierClient::friendlyTitle(const QString &id, const QString &title)
{
    if (id.compare(QStringLiteral("wechat"), Qt::CaseInsensitive) == 0
        || id.compare(QStringLiteral("weixin"), Qt::CaseInsensitive) == 0
        || title.compare(QStringLiteral("wechat"), Qt::CaseInsensitive) == 0
        || title.compare(QStringLiteral("weixin"), Qt::CaseInsensitive) == 0) {
        return QStringLiteral("微信");
    }
    if (!title.isEmpty())
        return title;
    if (id.contains(QStringLiteral("chrome_status_icon"), Qt::CaseInsensitive))
        return QStringLiteral("Google Chrome");
    if (id.contains(QStringLiteral("lark_status_icon"), Qt::CaseInsensitive))
        return QStringLiteral("飞书");
    if (id.compare(QStringLiteral("toolbox"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("JetBrains Toolbox");
    if (id.compare(QStringLiteral("uuyc"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("网易 UU 远程");
    if (id.compare(QStringLiteral("cc-switch"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("CC Switch");
    if (id.isEmpty())
        return QStringLiteral("后台应用");
    return id;
}

bool StatusNotifierClient::looksLikeInputMethod(const QString &id, const QString &title,
                                                const QString &iconName)
{
    return id.contains(QStringLiteral("fcitx"), Qt::CaseInsensitive)
        || title.contains(QStringLiteral("输入法"))
        || title.contains(QStringLiteral("Input Method"), Qt::CaseInsensitive)
        || iconName.contains(QStringLiteral("fcitx"), Qt::CaseInsensitive);
}

QString StatusNotifierClient::deriveInputLabel(const ItemInfo &item)
{
    if (item.iconName.contains(QStringLiteral("pinyin"), Qt::CaseInsensitive)
        || item.title.contains(QStringLiteral("拼音"))) {
        return QStringLiteral("拼");
    }
    if (item.iconName.contains(QStringLiteral("wubi"), Qt::CaseInsensitive))
        return QStringLiteral("五");
    if (item.iconName.contains(QStringLiteral("shuangpin"), Qt::CaseInsensitive))
        return QStringLiteral("双");
    if (item.isInputMethod)
        return QStringLiteral("中");
    return {};
}

QString StatusNotifierClient::iconForItem(const ItemInfo &item, const QVariantMap &properties)
{
    QImage attentionImage;
    const QVariant attentionPixmap = properties.value(QStringLiteral("AttentionIconPixmap"));
    if (item.status == QStringLiteral("NeedsAttention") && attentionPixmap.isValid())
        attentionImage = imageFromPixmapVariant(attentionPixmap);

    QImage image = imageFromPixmapVariant(properties.value(QStringLiteral("IconPixmap")));
    if (!attentionImage.isNull())
        image = attentionImage;

    if (!image.isNull()) {
        const QByteArray raw(reinterpret_cast<const char *>(image.constBits()),
                             image.sizeInBytes());
        const QString cacheKey = item.service + QLatin1Char('/') + item.path
            + QLatin1Char(':') + QString::number(static_cast<qulonglong>(qHash(raw)));
        const auto cached = m_iconCache.constFind(cacheKey);
        if (cached != m_iconCache.constEnd())
            return cached.value();
        const QString data = imageToDataUrl(image);
        if (!data.isEmpty())
            m_iconCache.insert(cacheKey, data);
        return data;
    }

    const QString attentionName = properties.value(QStringLiteral("AttentionIconName")).toString();
    const QString overlayName = properties.value(QStringLiteral("OverlayIconName")).toString();
    const QString themeCacheKey = QStringLiteral("theme:")
        + item.service + QLatin1Char('/') + item.path
        + QLatin1Char('|') + item.status
        + QLatin1Char('|') + item.iconThemePath
        + QLatin1Char('|') + item.iconName
        + QLatin1Char('|') + attentionName
        + QLatin1Char('|') + overlayName
        + QLatin1Char('|') + item.id;
    const auto cached = m_iconCache.constFind(themeCacheKey);
    if (cached != m_iconCache.constEnd())
        return cached.value();

    QString data = iconFromFileOrTheme(item.iconName, item.iconThemePath);
    if (data.isEmpty() && item.status == QStringLiteral("NeedsAttention"))
        data = iconFromFileOrTheme(attentionName, item.iconThemePath);
    if (data.isEmpty())
        data = iconFromFileOrTheme(overlayName, item.iconThemePath);
    if (data.isEmpty())
        data = knownApplicationIcon(item.id, item.title);
    if (data.isEmpty() && !item.id.isEmpty())
        data = iconFromFileOrTheme(item.id, item.iconThemePath);
    if (data.isEmpty() && !item.title.isEmpty())
        data = iconFromFileOrTheme(item.title, item.iconThemePath);

    // Never cache an empty lookup: the item may publish its icon later.
    if (!data.isEmpty())
        m_iconCache.insert(themeCacheKey, data);
    return data;
}

QVariantMap StatusNotifierClient::itemToVariant(const ItemInfo &item) const
{
    QVariantMap map;
    map.insert(QStringLiteral("key"), item.key);
    map.insert(QStringLiteral("service"), item.service);
    map.insert(QStringLiteral("path"), item.path);
    map.insert(QStringLiteral("id"), item.id);
    map.insert(QStringLiteral("title"), item.title);
    map.insert(QStringLiteral("icon"), item.iconData);
    map.insert(QStringLiteral("label"), item.label);
    map.insert(QStringLiteral("menu"), item.menuPath);
    map.insert(QStringLiteral("hasMenu"), !item.menuPath.isEmpty());
    map.insert(QStringLiteral("itemIsMenu"), item.itemIsMenu);
    map.insert(QStringLiteral("isInputMethod"), item.isInputMethod);
    map.insert(QStringLiteral("status"), item.status);
    return map;
}

void StatusNotifierClient::rebuildModels()
{
    QVariantList trayItems;
    QVariantMap inputMethod;
    QSet<QString> seen;
    bool hasInputMethod = false;

    for (const QString &key : std::as_const(m_order)) {
        const auto found = m_items.constFind(key);
        if (found == m_items.constEnd())
            continue;
        const ItemInfo &item = found.value();
        if (item.service.isEmpty() || item.path.isEmpty())
            continue;
        const QString dedupeKey = item.id + QLatin1Char('|') + item.title
            + QLatin1Char('|') + item.iconName + QLatin1Char('|') + item.iconData;
        if (seen.contains(dedupeKey))
            continue;
        seen.insert(dedupeKey);

        if (item.isInputMethod) {
            if (!hasInputMethod) {
                inputMethod = itemToVariant(item);
                hasInputMethod = true;
            }
            continue;
        }
        trayItems.append(itemToVariant(item));
    }

    if (trayItems != m_trayItems) {
        m_trayItems = trayItems;
        Q_EMIT trayItemsChanged();
    }
    if (inputMethod != m_inputMethod) {
        m_inputMethod = inputMethod;
        Q_EMIT inputMethodChanged();
    }
}

bool StatusNotifierClient::isKnownItem(const QString &service, const QString &path) const
{
    for (const ItemInfo &item : m_items) {
        if (item.service == service && item.path == path)
            return true;
    }
    return false;
}

bool StatusNotifierClient::isKnownMenu(const QString &service, const QString &menuPath) const
{
    if (service.isEmpty() || menuPath.isEmpty())
        return false;
    for (const ItemInfo &item : m_items) {
        if (item.service == service && item.menuPath == menuPath)
            return true;
    }
    return false;
}

void StatusNotifierClient::activateItem(const QString &service, const QString &path, int x, int y)
{
    if (!isKnownItem(service, path))
        return;
    QDBusMessage message = QDBusMessage::createMethodCall(
        service, path, QString::fromLatin1(kItemInterface), QStringLiteral("Activate"));
    message << x << y;
    QDBusConnection::sessionBus().asyncCall(message, kDBusTimeoutMs);
}
void StatusNotifierClient::contextMenu(const QString &service, const QString &path, int x, int y)
{
    if (!isKnownItem(service, path))
        return;
    QDBusMessage message = QDBusMessage::createMethodCall(
        service, path, QString::fromLatin1(kItemInterface), QStringLiteral("ContextMenu"));
    message << x << y;
    QDBusConnection::sessionBus().asyncCall(message, kDBusTimeoutMs);
}

void StatusNotifierClient::secondaryActivate(const QString &service, const QString &path,
                                             int x, int y)
{
    if (!isKnownItem(service, path))
        return;
    QDBusMessage message = QDBusMessage::createMethodCall(
        service, path, QString::fromLatin1(kItemInterface), QStringLiteral("SecondaryActivate"));
    message << x << y;
    QDBusConnection::sessionBus().asyncCall(message, kDBusTimeoutMs);
}

void StatusNotifierClient::scrollItem(const QString &service, const QString &path, int delta,
                                      const QString &orientation)
{
    if (!isKnownItem(service, path))
        return;
    QDBusMessage message = QDBusMessage::createMethodCall(
        service, path, QString::fromLatin1(kItemInterface), QStringLiteral("Scroll"));
    message << delta << orientation;
    QDBusConnection::sessionBus().asyncCall(message, kDBusTimeoutMs);
}

void StatusNotifierClient::readMenuNode(const QDBusArgument &argument, MenuNode *node)
{
    if (!node)
        return;
    node->id = 0;
    node->properties.clear();
    node->children.clear();

    argument.beginStructure();
    argument >> node->id;
    argument >> node->properties;
    argument.beginArray();
    while (!argument.atEnd()) {
        QVariant childValue = argument.asVariant();
        if (childValue.metaType() == QMetaType::fromType<QDBusVariant>())
            childValue = childValue.value<QDBusVariant>().variant();
        if (childValue.metaType() == QMetaType::fromType<QDBusArgument>()) {
            MenuNode child;
            readMenuNode(childValue.value<QDBusArgument>(), &child);
            node->children.append(child);
        }
    }
    argument.endArray();
    argument.endStructure();
}

QVariantList StatusNotifierClient::fetchMenu(const QString &service, const QString &path,
                                              int parentId)
{
    QVariantList result;
    if (!isKnownMenu(service, path) || !path.startsWith(QLatin1Char('/')))
        return result;

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return result;

    QDBusMessage aboutToShow = QDBusMessage::createMethodCall(
        service, path, QString::fromLatin1(kMenuInterface), QStringLiteral("AboutToShow"));
    aboutToShow << parentId;
    bus.call(aboutToShow, QDBus::Block, kDBusTimeoutMs);

    QDBusMessage message = QDBusMessage::createMethodCall(
        service, path, QString::fromLatin1(kMenuInterface), QStringLiteral("GetLayout"));
    message << parentId << 1
            << QStringList{
                   QStringLiteral("label"),
                   QStringLiteral("enabled"),
                   QStringLiteral("visible"),
                   QStringLiteral("type"),
                   QStringLiteral("children-display"),
                   QStringLiteral("toggle-type"),
                   QStringLiteral("toggle-state"),
               };
    const QDBusMessage reply = bus.call(message, QDBus::Block, kDBusTimeoutMs);
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().size() < 2)
        return result;

    const QVariant layoutArgument = reply.arguments().at(1);
    if (layoutArgument.metaType() != QMetaType::fromType<QDBusArgument>())
        return result;
    MenuNode root;
    readMenuNode(layoutArgument.value<QDBusArgument>(), &root);

    for (const MenuNode &child : root.children) {
        const QVariantMap properties = child.properties;
        if (!properties.value(QStringLiteral("visible"), true).toBool())
            continue;

        const QString type = properties.value(QStringLiteral("type")).toString();
        const bool separator = type == QStringLiteral("separator");
        QString label = properties.value(QStringLiteral("label")).toString();
        label.remove(QLatin1Char('_'));
        if (label.isEmpty() && !separator)
            continue;

        const bool hasChildren = properties.value(QStringLiteral("children-display")).toString()
                                     == QStringLiteral("submenu")
                              || !child.children.isEmpty();

        QVariantMap item;
        item.insert(QStringLiteral("id"), child.id);
        item.insert(QStringLiteral("label"), label);
        item.insert(QStringLiteral("enabled"),
                    !separator && properties.value(QStringLiteral("enabled"), true).toBool());
        item.insert(QStringLiteral("separator"), separator);
        item.insert(QStringLiteral("hasChildren"), hasChildren);
        item.insert(QStringLiteral("toggleType"),
                    properties.value(QStringLiteral("toggle-type")).toString());
        item.insert(QStringLiteral("checked"),
                    properties.value(QStringLiteral("toggle-state")).toInt() == 1);
        result.append(item);
    }

    while (!result.isEmpty() && result.constFirst().toMap().value(QStringLiteral("separator")).toBool())
        result.removeFirst();
    while (!result.isEmpty() && result.constLast().toMap().value(QStringLiteral("separator")).toBool())
        result.removeLast();
    return result;
}

void StatusNotifierClient::triggerMenuItem(const QString &service, const QString &path, int itemId)
{
    if (!isKnownMenu(service, path))
        return;
    QDBusMessage message = QDBusMessage::createMethodCall(
        service, path, QString::fromLatin1(kMenuInterface), QStringLiteral("Event"));
    message << itemId
            << QStringLiteral("clicked")
            << QVariant::fromValue(QDBusVariant(QVariant(0)))
            << static_cast<uint>(QDateTime::currentSecsSinceEpoch());
    QDBusConnection::sessionBus().asyncCall(message, kDBusTimeoutMs);
}
