// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#include "updatechecker.h"

#include <QCoreApplication>
#include <QDebug>
#include <QEventLoop>
#include <QFileInfo>
#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTimer>

namespace {

int failures = 0;

void expectTrue(bool value, const char *label)
{
    if (value)
        return;
    ++failures;
    qCritical().noquote() << "FAIL" << label;
}

void expectEqual(const QString &actual, const QString &expected, const char *label)
{
    if (actual == expected)
        return;
    ++failures;
    qCritical().noquote() << "FAIL" << label << "expected:" << expected << "actual:" << actual;
}

void expectNewer(const char *current, const char *candidate, bool expected)
{
    const bool actual = UpdateChecker::isNewerVersion(QString::fromLatin1(current),
                                                       QString::fromLatin1(candidate));
    if (actual == expected)
        return;
    ++failures;
    qCritical().noquote() << "FAIL" << current << "->" << candidate
                          << "expected:" << expected << "actual:" << actual;
}

void expectNetworkManifestCheck()
{
    QTcpServer server;
    if (!server.listen(QHostAddress::LocalHost, 0)) {
        ++failures;
        qCritical().noquote() << "FAIL local HTTP test server could not listen";
        return;
    }

    QByteArray body = R"JSON({
        "version": "9.9",
        "notes": "测试更新说明",
        "url": "https://example.com/deepin-topbar_9.9_amd64.deb",
        "releaseUrl": "https://example.com/release"
    })JSON";

    QObject::connect(&server, &QTcpServer::newConnection, &server, [&server, &body]() {
        while (QTcpSocket *socket = server.nextPendingConnection()) {
            QObject::connect(socket, &QTcpSocket::readyRead, socket, [socket, &body]() {
                const QByteArray response =
                    "HTTP/1.1 200 OK\r\n"
                    "Content-Type: application/json\r\n"
                    "Content-Length: " + QByteArray::number(body.size()) + "\r\n"
                    "Connection: close\r\n\r\n" + body;
                socket->write(response);
                socket->flush();
                socket->disconnectFromHost();
            });
            QObject::connect(socket, &QTcpSocket::disconnected,
                             socket, &QObject::deleteLater);
        }
    });

    const QByteArray manifestUrl = "http://127.0.0.1:"
        + QByteArray::number(server.serverPort()) + "/latest.json";
    qputenv("DEEPIN_TOPBAR_UPDATE_MANIFEST", manifestUrl);
    QTemporaryDir stateDir;
    const QByteArray statePath = stateDir.filePath(QStringLiteral("update-state.ini")).toUtf8();
    qputenv("DEEPIN_TOPBAR_UPDATE_STATE_FILE", statePath);

    UpdateChecker checker(QStringLiteral("1.2"));
    QEventLoop loop;
    QTimer timeout;
    timeout.setSingleShot(true);
    QObject::connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
    QObject::connect(&checker, &UpdateChecker::stateChanged, &checker, [&checker, &loop]() {
        if (!checker.checking() && checker.hasChecked())
            loop.quit();
    });

    timeout.start(5000);
    checker.checkForUpdates();
    loop.exec();

    if (checker.checking()) {
        ++failures;
        qCritical().noquote() << "FAIL update check timed out";
        return;
    }

    expectTrue(checker.updateAvailable(), "network check marks update available");
    expectTrue(checker.hasUnseenUpdate(), "new update is initially unseen");
    expectTrue(!checker.lastCheckFailed(), "network check did not fail");
    expectEqual(checker.latestVersion(), QStringLiteral("9.9"), "latest version");
    expectEqual(checker.releaseNotes(), QStringLiteral("测试更新说明"), "release notes");
    expectEqual(checker.downloadUrl(),
                QStringLiteral("https://example.com/deepin-topbar_9.9_amd64.deb"),
                "download url");
    expectEqual(checker.releaseUrl(), QStringLiteral("https://example.com/release"),
                "release url");

    checker.markUpdateSeen();
    expectTrue(!checker.hasUnseenUpdate(), "seeing update clears unseen state");
    expectTrue(checker.updateAvailable(), "seeing update keeps update available");
    expectTrue(QFileInfo::exists(QString::fromUtf8(statePath)),
               "seen update version is persisted");

    UpdateChecker restarted(QStringLiteral("1.2"));
    QEventLoop restartedLoop;
    QTimer restartedTimeout;
    restartedTimeout.setSingleShot(true);
    QObject::connect(&restartedTimeout, &QTimer::timeout,
                     &restartedLoop, &QEventLoop::quit);
    QObject::connect(&restarted, &UpdateChecker::stateChanged, &restarted,
                     [&restarted, &restartedLoop]() {
        if (!restarted.checking() && restarted.hasChecked())
            restartedLoop.quit();
    });
    restartedTimeout.start(5000);
    restarted.checkForUpdates();
    restartedLoop.exec();
    expectTrue(restarted.updateAvailable(), "restarted checker still sees update available");
    expectTrue(!restarted.hasUnseenUpdate(), "seen update stays dismissed after restart");

    body = R"JSON({
        "version": "10.0",
        "notes": "下一版本更新说明",
        "url": "https://example.com/deepin-topbar_10.0_amd64.deb"
    })JSON";
    UpdateChecker newer(QStringLiteral("1.2"));
    QEventLoop newerLoop;
    QTimer newerTimeout;
    newerTimeout.setSingleShot(true);
    QObject::connect(&newerTimeout, &QTimer::timeout, &newerLoop, &QEventLoop::quit);
    QObject::connect(&newer, &UpdateChecker::stateChanged, &newer,
                     [&newer, &newerLoop]() {
        if (!newer.checking() && newer.hasChecked())
            newerLoop.quit();
    });
    newerTimeout.start(5000);
    newer.checkForUpdates();
    newerLoop.exec();
    expectTrue(newer.hasUnseenUpdate(), "a newer version restores the unseen marker");

    qunsetenv("DEEPIN_TOPBAR_UPDATE_MANIFEST");
    qunsetenv("DEEPIN_TOPBAR_UPDATE_STATE_FILE");
}

} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    expectNewer("1.2", "1.3", true);
    expectNewer("1.2", "1.2", false);
    expectNewer("1.2", "1.2.0", false);
    expectNewer("1.2", "1.10", true);
    expectNewer("1.2", "1.1.9", false);
    expectNewer("1.2", "v1.3", true);
    expectNewer("1.0~beta", "1.0", true);
    expectNewer("1.0", "1.0-beta", false);
    expectNewer("1.0-beta", "1.0-rc", true);
    expectNewer("2.0.0", "1.99.99", false);
    expectNetworkManifestCheck();

    if (failures == 0)
        qInfo() << "updatechecker tests passed";
    return failures == 0 ? 0 : 1;
}
