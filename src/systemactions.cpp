// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#include "systemactions.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDebug>

namespace {

constexpr int kDBusTimeoutMs = 2500;

bool callMethod(const QDBusConnection &bus,
                const QString &service,
                const QString &path,
                const QString &interface,
                const QString &method,
                const QVariantList &arguments,
                QString *error)
{
    if (!bus.isConnected()) {
        if (error)
            *error = QStringLiteral("D-Bus 未连接");
        return false;
    }

    QDBusMessage message = QDBusMessage::createMethodCall(service, path, interface, method);
    message.setArguments(arguments);
    const QDBusMessage reply = bus.call(message, QDBus::Block, kDBusTimeoutMs);
    if (reply.type() == QDBusMessage::ReplyMessage) {
        if (error)
            error->clear();
        return true;
    }

    if (error) {
        *error = reply.errorMessage();
        if (error->isEmpty())
            *error = QStringLiteral("D-Bus 调用失败");
    }
    qWarning() << "SystemActions:" << interface << method << "failed:" << reply.errorMessage();
    return false;
}

bool callWithFallback(const QDBusConnection &primaryBus,
                      const QString &primaryService,
                      const QString &primaryPath,
                      const QString &primaryInterface,
                      const QString &primaryMethod,
                      const QVariantList &primaryArguments,
                      const QDBusConnection &fallbackBus,
                      const QString &fallbackService,
                      const QString &fallbackPath,
                      const QString &fallbackInterface,
                      const QString &fallbackMethod,
                      const QVariantList &fallbackArguments,
                      QString *error)
{
    QString primaryError;
    if (callMethod(primaryBus, primaryService, primaryPath, primaryInterface,
                   primaryMethod, primaryArguments, &primaryError))
        return true;

    QString fallbackError;
    if (callMethod(fallbackBus, fallbackService, fallbackPath, fallbackInterface,
                   fallbackMethod, fallbackArguments, &fallbackError))
        return true;

    if (error) {
        *error = primaryError;
        if (!fallbackError.isEmpty())
            *error += QStringLiteral(" / ") + fallbackError;
    }
    return false;
}

} // namespace

constexpr auto kLogin1Service = "org.freedesktop.login1";
constexpr auto kLogin1Path = "/org/freedesktop/login1";
constexpr auto kLogin1Interface = "org.freedesktop.login1.Manager";

constexpr auto kLauncherService = "org.deepin.dde.Launcher1";
constexpr auto kLauncherPath = "/org/deepin/dde/Launcher1";
constexpr auto kLauncherInterface = "org.deepin.dde.Launcher1";

constexpr auto kLockFrontService = "org.deepin.dde.LockFront1";
constexpr auto kLockFrontPath = "/org/deepin/dde/LockFront1";
constexpr auto kLockFrontInterface = "org.deepin.dde.LockFront1";

constexpr auto kShutdownFrontService = "org.deepin.dde.ShutdownFront1";
constexpr auto kShutdownFrontPath = "/org/deepin/dde/ShutdownFront1";
constexpr auto kShutdownFrontInterface = "org.deepin.dde.ShutdownFront1";

bool SystemActions::lockScreen(QString *error)
{
    return callWithFallback(QDBusConnection::sessionBus(),
                            QString::fromLatin1(kLockFrontService),
                            QString::fromLatin1(kLockFrontPath),
                            QString::fromLatin1(kLockFrontInterface),
                            QStringLiteral("Show"),
                            {},
                            QDBusConnection::systemBus(),
                            QString::fromLatin1(kLogin1Service),
                            QString::fromLatin1(kLogin1Path),
                            QString::fromLatin1(kLogin1Interface),
                            QStringLiteral("LockSessions"),
                            {},
                            error);
}

bool SystemActions::logout(QString *error)
{
    return callMethod(QDBusConnection::sessionBus(),
                      QString::fromLatin1(kShutdownFrontService),
                      QString::fromLatin1(kShutdownFrontPath),
                      QString::fromLatin1(kShutdownFrontInterface),
                      QStringLiteral("Logout"),
                      {},
                      error);
}

bool SystemActions::powerOff(QString *error)
{
    return callWithFallback(QDBusConnection::systemBus(),
                            QString::fromLatin1(kLogin1Service),
                            QString::fromLatin1(kLogin1Path),
                            QString::fromLatin1(kLogin1Interface),
                            QStringLiteral("PowerOff"),
                            {true},
                            QDBusConnection::sessionBus(),
                            QString::fromLatin1(kShutdownFrontService),
                            QString::fromLatin1(kShutdownFrontPath),
                            QString::fromLatin1(kShutdownFrontInterface),
                            QStringLiteral("Shutdown"),
                            {},
                            error);
}

bool SystemActions::reboot(QString *error)
{
    return callWithFallback(QDBusConnection::systemBus(),
                            QString::fromLatin1(kLogin1Service),
                            QString::fromLatin1(kLogin1Path),
                            QString::fromLatin1(kLogin1Interface),
                            QStringLiteral("Reboot"),
                            {true},
                            QDBusConnection::sessionBus(),
                            QString::fromLatin1(kShutdownFrontService),
                            QString::fromLatin1(kShutdownFrontPath),
                            QString::fromLatin1(kShutdownFrontInterface),
                            QStringLiteral("Restart"),
                            {},
                            error);
}

bool SystemActions::suspend(QString *error)
{
    return callWithFallback(QDBusConnection::systemBus(),
                            QString::fromLatin1(kLogin1Service),
                            QString::fromLatin1(kLogin1Path),
                            QString::fromLatin1(kLogin1Interface),
                            QStringLiteral("Suspend"),
                            {true},
                            QDBusConnection::sessionBus(),
                            QString::fromLatin1(kShutdownFrontService),
                            QString::fromLatin1(kShutdownFrontPath),
                            QString::fromLatin1(kShutdownFrontInterface),
                            QStringLiteral("Suspend"),
                            {},
                            error);
}

bool SystemActions::toggleLauncher(QString *error)
{
    return callMethod(QDBusConnection::sessionBus(),
                      QString::fromLatin1(kLauncherService),
                      QString::fromLatin1(kLauncherPath),
                      QString::fromLatin1(kLauncherInterface),
                      QStringLiteral("Toggle"),
                      {},
                      error);
}

bool SystemActions::perform(const QString &action, QString *error)
{
    if (action == QStringLiteral("lock"))
        return lockScreen(error);
    if (action == QStringLiteral("logout"))
        return logout(error);
    if (action == QStringLiteral("reboot"))
        return reboot(error);
    if (action == QStringLiteral("shutdown"))
        return powerOff(error);
    if (action == QStringLiteral("suspend"))
        return suspend(error);

    if (error)
        *error = QStringLiteral("未知操作");
    return false;
}
