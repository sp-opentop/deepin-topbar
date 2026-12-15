// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#include "systemstatus.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCall>
#include <QDBusPendingCallWatcher>
#include <QDBusVariant>
#include <QDebug>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaType>

#include <algorithm>
#include <functional>
#include <utility>

namespace {

constexpr int kDBusTimeoutMs = 900;

constexpr auto kNmService = "org.freedesktop.NetworkManager";
constexpr auto kNmPath = "/org/freedesktop/NetworkManager";
constexpr auto kNmInterface = "org.freedesktop.NetworkManager";
constexpr auto kPropsInterface = "org.freedesktop.DBus.Properties";

constexpr auto kBluetoothSessionService = "org.deepin.dde.Bluetooth1";
constexpr auto kBluetoothSessionPath = "/org/deepin/dde/Bluetooth1";
constexpr auto kBluetoothSessionInterface = "org.deepin.dde.Bluetooth1";

constexpr auto kAudioService = "org.deepin.dde.Audio1";
constexpr auto kAudioPath = "/org/deepin/dde/Audio1";
constexpr auto kAudioInterface = "org.deepin.dde.Audio1";
constexpr auto kAudioSinkInterface = "org.deepin.dde.Audio1.Sink";

constexpr auto kUPowerService = "org.freedesktop.UPower";
constexpr auto kUPowerDevicePath = "/org/freedesktop/UPower/devices/DisplayDevice";
constexpr auto kUPowerDeviceInterface = "org.freedesktop.UPower.Device";

constexpr auto kNotificationService = "org.deepin.dde.Notification1";
constexpr auto kNotificationPath = "/org/deepin/dde/Notification1";
constexpr auto kNotificationInterface = "org.deepin.dde.Notification1";
constexpr auto kNotificationCenterService = "org.deepin.dde.shell";
constexpr auto kNotificationCenterPath = "/org/deepin/dde/shell/notification/center";
constexpr auto kNotificationCenterInterface = "org.deepin.dde.shell.notification.center";

constexpr auto kSearchService = "com.deepin.dde.GrandSearch";
constexpr auto kSearchPath = "/com/deepin/dde/GrandSearch";
constexpr auto kSearchInterface = "com.deepin.dde.GrandSearch";

constexpr auto kControlCenterService = "org.deepin.dde.ControlCenter1";
constexpr auto kControlCenterPath = "/org/deepin/dde/ControlCenter1";
constexpr auto kControlCenterInterface = "org.deepin.dde.ControlCenter1";

QDBusMessage methodCall(const char *service, const char *path, const char *interface,
                        const char *method)
{
    return QDBusMessage::createMethodCall(QString::fromLatin1(service),
                                          QString::fromLatin1(path),
                                          QString::fromLatin1(interface),
                                          QString::fromLatin1(method));
}

QDBusMessage propertiesGetAll(const char *service, const char *path, const char *interface)
{
    QDBusMessage message = QDBusMessage::createMethodCall(QString::fromLatin1(service),
                                                           QString::fromLatin1(path),
                                                           QString::fromLatin1(kPropsInterface),
                                                           QStringLiteral("GetAll"));
    message << QString::fromLatin1(interface);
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

QString objectPathFromValue(const QVariant &value)
{
    if (value.metaType() == QMetaType::fromType<QDBusObjectPath>())
        return value.value<QDBusObjectPath>().path();
    if (value.metaType() == QMetaType::fromType<QDBusArgument>()) {
        const QVariant unwrapped = qdbus_cast<QVariant>(value.value<QDBusArgument>());
        if (unwrapped.metaType() == QMetaType::fromType<QDBusObjectPath>())
            return unwrapped.value<QDBusObjectPath>().path();
        return unwrapped.toString();
    }
    return value.toString();
}

template<typename Handler>
void watchAsyncCall(QObject *context, const QDBusPendingCall &call, Handler &&handler)
{
    if (call.isError()) {
        QDBusMessage reply = call.reply();
        handler(reply);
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

SystemStatus::SystemStatus(QObject *parent)
    : QObject(parent)
{
    m_pollTimer.setInterval(2500);
    connect(&m_pollTimer, &QTimer::timeout, this, &SystemStatus::refresh);
    m_volumeTimer.setSingleShot(true);
    m_volumeTimer.setInterval(120);
    connect(&m_volumeTimer, &QTimer::timeout, this, &SystemStatus::flushVolume);
}

void SystemStatus::start()
{
    if (m_started)
        return;
    m_started = true;
    m_pollTimer.start();
    refresh();
}

void SystemStatus::refresh()
{
    refreshNetwork();
    refreshBluetooth();
    refreshAudio();
    refreshBattery();
    refreshNotifications();
}

QString SystemStatus::normalizeNetworkType(const QString &type)
{
    if (type.startsWith(QStringLiteral("802-11-wireless")))
        return QStringLiteral("wifi");
    if (type.startsWith(QStringLiteral("802-3-ethernet")))
        return QStringLiteral("ethernet");
    if (type.contains(QStringLiteral("vpn"), Qt::CaseInsensitive)
        || type.contains(QStringLiteral("wireguard"), Qt::CaseInsensitive)) {
        return QStringLiteral("vpn");
    }
    if (type.contains(QStringLiteral("gsm"), Qt::CaseInsensitive)
        || type.contains(QStringLiteral("cdma"), Qt::CaseInsensitive)) {
        return QStringLiteral("cellular");
    }
    return type.isEmpty() ? QString() : QStringLiteral("other");
}

QString SystemStatus::formatDuration(qlonglong seconds)
{
    if (seconds <= 0)
        return {};
    const qlonglong hours = seconds / 3600;
    const qlonglong minutes = (seconds % 3600) / 60;
    if (hours > 0)
        return QStringLiteral("%1 小时 %2 分钟").arg(hours).arg(minutes);
    return QStringLiteral("%1 分钟").arg(std::max<qlonglong>(1, minutes));
}

void SystemStatus::setNetworkState(bool available, bool online, const QString &status,
                                   const QString &name, const QString &type)
{
    const bool changed = available != m_networkAvailable
                      || online != m_networkOnline
                      || status != m_networkStatus
                      || name != m_networkName
                      || type != m_networkType;
    if (!changed)
        return;
    m_networkAvailable = available;
    m_networkOnline = online;
    m_networkStatus = status;
    m_networkName = name;
    m_networkType = type;
    Q_EMIT networkChanged();
}

void SystemStatus::setBluetoothState(bool available, bool enabled, const QString &name)
{
    if (available == m_bluetoothAvailable
        && enabled == m_bluetoothEnabled
        && name == m_bluetoothName) {
        return;
    }
    m_bluetoothAvailable = available;
    m_bluetoothEnabled = enabled;
    m_bluetoothName = name;
    Q_EMIT bluetoothChanged();
}

void SystemStatus::setAudioState(bool available, int volume, bool muted, const QString &sinkName)
{
    volume = qBound(0, volume, 100);
    if (available == m_audioAvailable
        && volume == m_volume
        && muted == m_muted
        && sinkName == m_audioSinkName) {
        return;
    }
    m_audioAvailable = available;
    m_volume = volume;
    m_muted = muted;
    m_audioSinkName = sinkName;
    Q_EMIT audioChanged();
}

void SystemStatus::setBatteryState(bool available, int percent, bool charging, bool full,
                                   int state, const QString &detail)
{
    percent = qBound(0, percent, 100);
    if (available == m_batteryAvailable
        && percent == m_batteryPercent
        && charging == m_batteryCharging
        && full == m_batteryFull
        && state == m_batteryState
        && detail == m_batteryDetail) {
        return;
    }
    m_batteryAvailable = available;
    m_batteryPercent = percent;
    m_batteryCharging = charging;
    m_batteryFull = full;
    m_batteryState = state;
    m_batteryDetail = detail;
    Q_EMIT batteryChanged();
}

void SystemStatus::setNotificationState(bool available, int count)
{
    count = std::max(0, count);
    if (available == m_notificationAvailable && count == m_notificationCount)
        return;
    m_notificationAvailable = available;
    m_notificationCount = count;
    Q_EMIT notificationChanged();
}

void SystemStatus::refreshNetwork()
{
    if (m_networkPending)
        return;

    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) {
        setNetworkState(false, false, QStringLiteral("unavailable"), {}, {});
        return;
    }

    m_networkPending = true;
    const QDBusMessage message = propertiesGetAll(kNmService, kNmPath, kNmInterface);
    watchAsyncCall(this, bus.asyncCall(message, kDBusTimeoutMs),
                   [this, bus](const QDBusMessage &reply) {
        m_networkPending = false;
        if (reply.type() != QDBusMessage::ReplyMessage) {
            setNetworkState(false, false, QStringLiteral("unavailable"), {}, {});
            return;
        }

        const QVariantMap properties = propertyMapFromReply(reply);
        if (properties.isEmpty()) {
            setNetworkState(false, false, QStringLiteral("unavailable"), {}, {});
            return;
        }

        const uint state = properties.value(QStringLiteral("State")).toUInt();
        const uint connectivity = properties.value(QStringLiteral("Connectivity")).toUInt();
        const bool online = state >= 70U || connectivity >= 3U;
        QString status = QStringLiteral("disconnected");
        if (online)
            status = QStringLiteral("connected");
        else if (state >= 40U)
            status = QStringLiteral("connecting");
        else if (state == 20U)
            status = QStringLiteral("unavailable");

        const QString type = normalizeNetworkType(
            properties.value(QStringLiteral("PrimaryConnectionType")).toString());
        const QString primaryPath = objectPathFromValue(
            properties.value(QStringLiteral("PrimaryConnection")));

        setNetworkState(true, online, status,
                        (primaryPath.isEmpty() || primaryPath == QStringLiteral("/"))
                            ? QString() : m_networkName,
                        type);

        if (primaryPath.isEmpty() || primaryPath == QStringLiteral("/")) {
            setNetworkState(true, online, status, {}, type);
            return;
        }

        QDBusMessage activeMessage = QDBusMessage::createMethodCall(
            QString::fromLatin1(kNmService), primaryPath,
            QString::fromLatin1(kPropsInterface), QStringLiteral("GetAll"));
        activeMessage << QStringLiteral("org.freedesktop.NetworkManager.Connection.Active");

        watchAsyncCall(this, bus.asyncCall(activeMessage, kDBusTimeoutMs),
                       [this, online, status, type](const QDBusMessage &activeReply) {
            if (activeReply.type() != QDBusMessage::ReplyMessage) {
                setNetworkState(true, online, status, {}, type);
                return;
            }
            const QVariantMap activeProperties = propertyMapFromReply(activeReply);
            const QString id = activeProperties.value(QStringLiteral("Id")).toString();
            const QString activeType = activeProperties.value(QStringLiteral("Type")).toString();
            setNetworkState(true, online, status, id,
                            activeType.isEmpty() ? type : normalizeNetworkType(activeType));
        });
    });
}

void SystemStatus::refreshBluetooth()
{
    if (m_bluetoothPending)
        return;

    QDBusConnection session = QDBusConnection::sessionBus();
    if (!session.isConnected()) {
        setBluetoothState(false, false, {});
        return;
    }

    m_bluetoothPending = true;
    QDBusMessage message = methodCall(kBluetoothSessionService, kBluetoothSessionPath,
                                      kBluetoothSessionInterface, "GetAdapters");
    watchAsyncCall(this, session.asyncCall(message, kDBusTimeoutMs),
                   [this, session](const QDBusMessage &reply) {
        if (reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty()) {
            m_bluetoothPending = false;
            const QString json = reply.arguments().constFirst().toString();
            const QJsonArray adapters = QJsonDocument::fromJson(json.toUtf8()).array();
            if (!adapters.isEmpty()) {
                const QJsonObject adapter = adapters.at(0).toObject();
                m_adapterPath = adapter.value(QStringLiteral("Path")).toString();
                setBluetoothState(true,
                                  adapter.value(QStringLiteral("Powered")).toBool(false),
                                  adapter.value(QStringLiteral("Alias")).toString(
                                      adapter.value(QStringLiteral("Name")).toString()));
                return;
            }
        }

        // Fall back to BlueZ directly for sessions without the Deepin wrapper.
        QDBusConnection system = QDBusConnection::systemBus();
        if (!system.isConnected()) {
            m_bluetoothPending = false;
            setBluetoothState(false, false, {});
            return;
        }
        QDBusMessage fallback = propertiesGetAll("org.bluez", "/org/bluez/hci0",
                                                 "org.bluez.Adapter1");
        watchAsyncCall(this, system.asyncCall(fallback, kDBusTimeoutMs),
                       [this](const QDBusMessage &fallbackReply) {
            m_bluetoothPending = false;
            if (fallbackReply.type() != QDBusMessage::ReplyMessage) {
                setBluetoothState(false, false, {});
                return;
            }
            const QVariantMap properties = propertyMapFromReply(fallbackReply);
            if (properties.isEmpty()) {
                setBluetoothState(false, false, {});
                return;
            }
            m_adapterPath = QStringLiteral("/org/bluez/hci0");
            setBluetoothState(true,
                              properties.value(QStringLiteral("Powered")).toBool(),
                              properties.value(QStringLiteral("Alias")).toString());
        });
    });
}

void SystemStatus::refreshAudio()
{
    if (m_audioPending)
        return;

    QDBusConnection session = QDBusConnection::sessionBus();
    if (!session.isConnected()) {
        setAudioState(false, m_volume, m_muted, {});
        return;
    }

    m_audioPending = true;
    const QDBusMessage rootMessage = propertiesGetAll(kAudioService, kAudioPath, kAudioInterface);
    watchAsyncCall(this, session.asyncCall(rootMessage, kDBusTimeoutMs),
                   [this, session](const QDBusMessage &reply) {
        if (reply.type() != QDBusMessage::ReplyMessage) {
            m_audioPending = false;
            setAudioState(false, m_volume, m_muted, {});
            return;
        }
        const QVariantMap rootProperties = propertyMapFromReply(reply);
        const QString sinkPath = objectPathFromValue(
            rootProperties.value(QStringLiteral("DefaultSink")));
        if (sinkPath.isEmpty() || sinkPath == QStringLiteral("/")) {
            m_audioPending = false;
            m_defaultSinkPath.clear();
            setAudioState(false, m_volume, m_muted, {});
            return;
        }
        m_defaultSinkPath = sinkPath;

        QDBusMessage sinkMessage = QDBusMessage::createMethodCall(
            QString::fromLatin1(kAudioService), sinkPath,
            QString::fromLatin1(kPropsInterface), QStringLiteral("GetAll"));
        sinkMessage << QString::fromLatin1(kAudioSinkInterface);
        watchAsyncCall(this, session.asyncCall(sinkMessage, kDBusTimeoutMs),
                       [this](const QDBusMessage &sinkReply) {
            m_audioPending = false;
            if (sinkReply.type() != QDBusMessage::ReplyMessage) {
                setAudioState(false, m_volume, m_muted, {});
                return;
            }
            const QVariantMap properties = propertyMapFromReply(sinkReply);
            if (properties.isEmpty()) {
                setAudioState(false, m_volume, m_muted, {});
                return;
            }
            const double volume = properties.value(QStringLiteral("Volume")).toDouble();
            const bool muted = properties.value(QStringLiteral("Mute")).toBool();
            setAudioState(true,
                          qRound(std::clamp(volume, 0.0, 1.0) * 100.0),
                          muted,
                          properties.value(QStringLiteral("Description")).toString());
        });
    });
}

void SystemStatus::refreshBattery()
{
    if (m_batteryPending)
        return;

    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) {
        setBatteryState(false, 0, false, false, 0, {});
        return;
    }

    m_batteryPending = true;
    const QDBusMessage message = propertiesGetAll(kUPowerService, kUPowerDevicePath,
                                                  kUPowerDeviceInterface);
    watchAsyncCall(this, bus.asyncCall(message, kDBusTimeoutMs),
                   [this](const QDBusMessage &reply) {
        m_batteryPending = false;
        if (reply.type() != QDBusMessage::ReplyMessage) {
            setBatteryState(false, 0, false, false, 0, {});
            return;
        }
        const QVariantMap properties = propertyMapFromReply(reply);
        const bool present = properties.value(QStringLiteral("IsPresent")).toBool();
        if (properties.isEmpty() || !present) {
            setBatteryState(false, 0, false, false, 0, {});
            return;
        }

        const int percent = qRound(properties.value(QStringLiteral("Percentage")).toDouble());
        const int state = properties.value(QStringLiteral("State")).toInt();
        const qlonglong timeToEmpty = properties.value(QStringLiteral("TimeToEmpty")).toLongLong();
        const qlonglong timeToFull = properties.value(QStringLiteral("TimeToFull")).toLongLong();
        const bool charging = state == 1 || state == 5;
        const bool full = state == 4 || percent >= 100;

        QString detail;
        if (full)
            detail = QStringLiteral("已充满");
        else if (state == 1)
            detail = timeToFull > 0
                ? QStringLiteral("%1 后充满").arg(formatDuration(timeToFull))
                : QStringLiteral("正在充电");
        else if (state == 2)
            detail = timeToEmpty > 0
                ? QStringLiteral("预计剩余 %1").arg(formatDuration(timeToEmpty))
                : QStringLiteral("正在使用电池");
        else if (state == 5)
            detail = QStringLiteral("已接通电源");

        setBatteryState(true, percent, charging, full, state, detail);
    });
}

void SystemStatus::refreshNotifications()
{
    if (m_notificationPending)
        return;

    QDBusConnection session = QDBusConnection::sessionBus();
    if (!session.isConnected()) {
        setNotificationState(false, 0);
        return;
    }

    m_notificationPending = true;
    const QDBusMessage message = propertiesGetAll(kNotificationService, kNotificationPath,
                                                  kNotificationInterface);
    watchAsyncCall(this, session.asyncCall(message, kDBusTimeoutMs),
                   [this](const QDBusMessage &reply) {
        m_notificationPending = false;
        if (reply.type() != QDBusMessage::ReplyMessage) {
            setNotificationState(false, 0);
            return;
        }
        const QVariantMap properties = propertyMapFromReply(reply);
        setNotificationState(!properties.isEmpty(),
                             properties.value(QStringLiteral("recordCount")).toInt());
    });
}

void SystemStatus::setVolume(int percent)
{
    percent = qBound(0, percent, 100);
    if (!m_audioAvailable) {
        setAudioState(m_audioAvailable, percent, m_muted, m_audioSinkName);
        return;
    }
    setAudioState(true, percent, m_muted, m_audioSinkName);
    m_pendingVolume = percent;
    m_volumeTimer.start();
}

void SystemStatus::adjustVolume(int delta)
{
    setVolume(m_volume + delta);
}

void SystemStatus::flushVolume()
{
    if (!m_audioAvailable || m_defaultSinkPath.isEmpty() || m_pendingVolume < 0)
        return;
    const double volume = static_cast<double>(m_pendingVolume) / 100.0;
    m_pendingVolume = -1;

    QDBusConnection session = QDBusConnection::sessionBus();
    if (!session.isConnected())
        return;
    QDBusMessage message = QDBusMessage::createMethodCall(
        QString::fromLatin1(kAudioService), m_defaultSinkPath,
        QString::fromLatin1(kAudioSinkInterface), QStringLiteral("SetVolume"));
    message << volume << true;
    session.asyncCall(message, kDBusTimeoutMs);
}

void SystemStatus::toggleMute()
{
    if (!m_audioAvailable || m_defaultSinkPath.isEmpty())
        return;
    const bool target = !m_muted;
    setAudioState(true, m_volume, target, m_audioSinkName);

    QDBusConnection session = QDBusConnection::sessionBus();
    if (!session.isConnected())
        return;
    QDBusMessage message = QDBusMessage::createMethodCall(
        QString::fromLatin1(kAudioService), m_defaultSinkPath,
        QString::fromLatin1(kAudioSinkInterface), QStringLiteral("SetMute"));
    message << target;
    session.asyncCall(message, kDBusTimeoutMs);
}

void SystemStatus::toggleBluetooth()
{
    if (!m_bluetoothAvailable || m_adapterPath.isEmpty())
        return;
    const bool target = !m_bluetoothEnabled;
    setBluetoothState(true, target, m_bluetoothName);

    QDBusConnection session = QDBusConnection::sessionBus();
    if (session.isConnected()) {
        QDBusMessage message = methodCall(kBluetoothSessionService, kBluetoothSessionPath,
                                          kBluetoothSessionInterface, "SetAdapterPowered");
        message << m_adapterPath << target;
        watchAsyncCall(this, session.asyncCall(message, kDBusTimeoutMs),
                       [this, target](const QDBusMessage &reply) {
            if (reply.type() == QDBusMessage::ReplyMessage)
                return;
            QDBusConnection system = QDBusConnection::systemBus();
            if (!system.isConnected())
                return;
            QDBusMessage setProperty = QDBusMessage::createMethodCall(
                QStringLiteral("org.bluez"), m_adapterPath,
                QString::fromLatin1(kPropsInterface), QStringLiteral("Set"));
            setProperty << QStringLiteral("org.bluez.Adapter1")
                        << QStringLiteral("Powered")
                        << QVariant::fromValue(QDBusVariant(target));
            system.asyncCall(setProperty, kDBusTimeoutMs);
        });
    }
}

bool SystemStatus::callAndLog(const QString &service, const QString &path,
                              const QString &interface, const QString &method,
                              const QVariantList &arguments)
{
    QDBusConnection session = QDBusConnection::sessionBus();
    if (!session.isConnected())
        return false;
    QDBusMessage message = QDBusMessage::createMethodCall(service, path, interface, method);
    message.setArguments(arguments);
    const QDBusPendingCall call = session.asyncCall(message, kDBusTimeoutMs);
    if (call.isError()) {
        qWarning() << "SystemStatus:" << interface << method << "failed:" << call.error().message();
        return false;
    }
    return true;
}

void SystemStatus::openNetworkSettings()
{
    openControlCenterModule(QStringLiteral("network"));
}

void SystemStatus::openBluetoothSettings()
{
    openControlCenterModule(QStringLiteral("bluetooth"));
}

void SystemStatus::openSearch()
{
    callAndLog(QString::fromLatin1(kSearchService), QString::fromLatin1(kSearchPath),
               QString::fromLatin1(kSearchInterface), QStringLiteral("SetVisible"),
               {QVariant(true)});
}

void SystemStatus::toggleNotificationCenter()
{
    callAndLog(QString::fromLatin1(kNotificationCenterService),
               QString::fromLatin1(kNotificationCenterPath),
               QString::fromLatin1(kNotificationCenterInterface), QStringLiteral("Toggle"));
}

void SystemStatus::toggleControlCenter()
{
    callAndLog(QString::fromLatin1(kControlCenterService),
               QString::fromLatin1(kControlCenterPath),
               QString::fromLatin1(kControlCenterInterface), QStringLiteral("Toggle"));
}

void SystemStatus::openControlCenterModule(const QString &module)
{
    if (module.isEmpty()) {
        toggleControlCenter();
        return;
    }
    callAndLog(QString::fromLatin1(kControlCenterService),
               QString::fromLatin1(kControlCenterPath),
               QString::fromLatin1(kControlCenterInterface), QStringLiteral("ShowModule"),
               {module});
}
