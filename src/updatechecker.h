// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QTimer>

class QNetworkAccessManager;
class QNetworkReply;

class UpdateChecker final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool checking READ checking NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool hasChecked READ hasChecked NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool updateAvailable READ updateAvailable NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool hasUnseenUpdate READ hasUnseenUpdate NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool lastCheckFailed READ lastCheckFailed NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString latestVersion READ latestVersion NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString releaseNotes READ releaseNotes NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString downloadUrl READ downloadUrl NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString releaseUrl READ releaseUrl NOTIFY stateChanged FINAL)

public:
    explicit UpdateChecker(const QString &currentVersion, QObject *parent = nullptr);

    void start();
    void setAutoCheckEnabled(bool enabled);
    bool autoCheckEnabled() const { return m_autoCheckEnabled; }

    bool checking() const { return m_checking; }
    bool hasChecked() const { return m_hasChecked; }
    bool updateAvailable() const { return m_updateAvailable; }
    bool hasUnseenUpdate() const;
    bool lastCheckFailed() const { return m_lastCheckFailed; }
    QString latestVersion() const { return m_latestVersion; }
    QString releaseNotes() const { return m_releaseNotes; }
    QString downloadUrl() const { return m_downloadUrl; }
    QString releaseUrl() const { return m_releaseUrl; }

    Q_INVOKABLE void checkForUpdates();
    Q_INVOKABLE void markUpdateSeen();
    Q_INVOKABLE void openDownloadPage();

    static bool isNewerVersion(const QString &current, const QString &candidate);

Q_SIGNALS:
    void stateChanged();

private Q_SLOTS:
    void onReplyFinished();

private:
    enum class Source {
        SelfHostedManifest,
        GitHubManifest,
        JsDelivrManifest,
        GitHubRelease
    };

    struct Manifest {
        QString version;
        QString notes;
        QString downloadUrl;
        QString releaseUrl;
    };

    void requestNextSource();
    void startRequest(Source source);
    bool parseDocument(Source source, const QByteArray &data, Manifest *manifest) const;
    static bool parseManifestObject(const QJsonObject &object, Manifest *manifest);
    static bool parseGitHubReleaseObject(const QJsonObject &object, Manifest *manifest);
    static QString firstString(const QJsonObject &object, const QStringList &keys);
    static QString sanitizedUrl(const QString &value);
    static QString stripVersionPrefix(QString version);
    void applyResult(const Manifest &manifest);
    void finishFailure();
    void scheduleNextAutoCheck();

    QString m_currentVersion;
    QNetworkAccessManager *m_network = nullptr;
    QPointer<QNetworkReply> m_reply;
    QTimer m_autoCheckTimer;
    QTimer m_checkDeadline;
    QTimer m_requestTimeout;

    bool m_started = false;
    bool m_autoCheckEnabled = true;
    bool m_checking = false;
    bool m_hasChecked = false;
    bool m_updateAvailable = false;
    bool m_lastCheckFailed = false;
    bool m_deadlineExpired = false;
    QString m_latestVersion;
    QString m_seenVersion;
    QString m_releaseNotes;
    QString m_downloadUrl;
    QString m_releaseUrl;
    Source m_currentSource = Source::SelfHostedManifest;
    int m_sourceIndex = -1;
};
