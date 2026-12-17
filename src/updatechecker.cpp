// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#include "updatechecker.h"

#include <QDebug>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QList>
#include <QNetworkAccessManager>
#include <QNetworkProxyFactory>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QStandardPaths>
#include <QSysInfo>
#include <QUrl>

namespace {

constexpr int kInitialCheckDelayMs = 8 * 1000;
constexpr int kPeriodicCheckIntervalMs = 24 * 60 * 60 * 1000;
constexpr int kRetryCheckIntervalMs = 6 * 60 * 60 * 1000;
constexpr int kRequestTimeoutMs = 8 * 1000;
constexpr int kTotalCheckTimeoutMs = 15 * 1000;
constexpr auto kProjectUrl = "https://github.com/sp-opentop/deepin-topbar";

QString updateStateFilePath()
{
    const QString overridePath = qEnvironmentVariable("DEEPIN_TOPBAR_UPDATE_STATE_FILE").trimmed();
    if (!overridePath.isEmpty())
        return overridePath;

    QString configDir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    if (configDir.isEmpty())
        configDir = QDir::homePath() + QStringLiteral("/.config");
    return configDir + QStringLiteral("/deepin-topbar/update-state.ini");
}

bool versionsEquivalent(const QString &left, const QString &right)
{
    return !UpdateChecker::isNewerVersion(left, right)
        && !UpdateChecker::isNewerVersion(right, left);
}

struct ParsedVersion
{
    QList<int> numbers;
    QString suffix;
};

ParsedVersion parseVersion(QString text)
{
    text = text.trimmed();
    if (text.size() > 1
        && (text.at(0) == QLatin1Char('v') || text.at(0) == QLatin1Char('V'))
        && text.at(1).isDigit()) {
        text.remove(0, 1);
    }

    ParsedVersion parsed;
    int index = 0;
    while (index < text.size()) {
        if (text.at(index) == QLatin1Char('.')) {
            ++index;
            continue;
        }
        if (!text.at(index).isDigit())
            break;

        const int start = index;
        while (index < text.size() && text.at(index).isDigit())
            ++index;
        parsed.numbers.append(text.mid(start, index - start).toInt());

        if (index < text.size() && text.at(index) == QLatin1Char('.'))
            ++index;
        else
            break;
    }

    if (parsed.numbers.isEmpty())
        parsed.numbers.append(0);

    QString suffix = text.mid(index).trimmed().toLower();
    while (!suffix.isEmpty()
           && (suffix.at(0) == QLatin1Char('.')
               || suffix.at(0) == QLatin1Char('-')
               || suffix.at(0) == QLatin1Char('~')
               || suffix.at(0) == QLatin1Char('_'))) {
        suffix.remove(0, 1);
    }
    parsed.suffix = suffix;
    return parsed;
}

QString debUrlFromAssets(const QJsonArray &assets)
{
    const QString architecture = QSysInfo::currentCpuArchitecture().toLower();
    QString preferredArchitecture;
    if (architecture.contains(QStringLiteral("x86_64"))
        || architecture.contains(QStringLiteral("amd64"))) {
        preferredArchitecture = QStringLiteral("amd64");
    } else if (architecture.contains(QStringLiteral("arm64"))
               || architecture.contains(QStringLiteral("aarch64"))) {
        preferredArchitecture = QStringLiteral("arm64");
    }

    QString fallback;
    for (const QJsonValue &value : assets) {
        if (!value.isObject())
            continue;
        const QJsonObject asset = value.toObject();
        const QString name = asset.value(QStringLiteral("name")).toString();
        if (!name.endsWith(QStringLiteral(".deb"), Qt::CaseInsensitive))
            continue;

        const QString url = asset.value(QStringLiteral("browser_download_url")).toString();
        if (url.isEmpty())
            continue;
        if (fallback.isEmpty())
            fallback = url;
        if (!preferredArchitecture.isEmpty()
            && name.contains(preferredArchitecture, Qt::CaseInsensitive)) {
            return url;
        }
    }
    return fallback;
}

} // namespace

UpdateChecker::UpdateChecker(const QString &currentVersion, QObject *parent)
    : QObject(parent)
    , m_currentVersion(stripVersionPrefix(currentVersion))
    , m_network(new QNetworkAccessManager(this))
{
    QNetworkProxyFactory::setUseSystemConfiguration(true);

    const QSettings settings(updateStateFilePath(), QSettings::IniFormat);
    m_seenVersion = stripVersionPrefix(
        settings.value(QStringLiteral("seenVersion")).toString());

    m_autoCheckTimer.setSingleShot(true);
    m_checkDeadline.setSingleShot(true);
    m_requestTimeout.setSingleShot(true);

    connect(&m_autoCheckTimer, &QTimer::timeout, this, &UpdateChecker::checkForUpdates);
    connect(&m_checkDeadline, &QTimer::timeout, this, [this]() {
        m_deadlineExpired = true;
        if (m_reply)
            m_reply->abort();
        else
            finishFailure();
    });
    connect(&m_requestTimeout, &QTimer::timeout, this, [this]() {
        if (m_reply)
            m_reply->abort();
    });
}

void UpdateChecker::start()
{
    if (m_started)
        return;
    m_started = true;
    if (m_autoCheckEnabled)
        m_autoCheckTimer.start(kInitialCheckDelayMs);
}

void UpdateChecker::setAutoCheckEnabled(bool enabled)
{
    if (m_autoCheckEnabled == enabled)
        return;
    m_autoCheckEnabled = enabled;
    m_autoCheckTimer.stop();
    if (m_started && enabled)
        m_autoCheckTimer.start(kInitialCheckDelayMs);
}

bool UpdateChecker::hasUnseenUpdate() const
{
    if (!m_updateAvailable || m_latestVersion.isEmpty())
        return false;
    if (m_seenVersion.isEmpty())
        return true;
    return !versionsEquivalent(m_latestVersion, m_seenVersion);
}

void UpdateChecker::markUpdateSeen()
{
    if (!hasUnseenUpdate())
        return;

    m_seenVersion = m_latestVersion;
    const QString path = updateStateFilePath();
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSettings settings(path, QSettings::IniFormat);
    settings.setValue(QStringLiteral("seenVersion"), m_seenVersion);
    settings.sync();
    if (settings.status() != QSettings::NoError)
        qWarning() << "UpdateChecker: failed to persist seen update version";
    Q_EMIT stateChanged();
}

bool UpdateChecker::isNewerVersion(const QString &current, const QString &candidate)
{
    const ParsedVersion currentParsed = parseVersion(current);
    const ParsedVersion candidateParsed = parseVersion(candidate);

    const int count = qMax(currentParsed.numbers.size(), candidateParsed.numbers.size());
    for (int i = 0; i < count; ++i) {
        const int currentPart = i < currentParsed.numbers.size()
                              ? currentParsed.numbers.at(i) : 0;
        const int candidatePart = i < candidateParsed.numbers.size()
                                ? candidateParsed.numbers.at(i) : 0;
        if (candidatePart != currentPart)
            return candidatePart > currentPart;
    }

    if (currentParsed.suffix == candidateParsed.suffix)
        return false;
    if (currentParsed.suffix.isEmpty() && !candidateParsed.suffix.isEmpty())
        return false;
    if (!currentParsed.suffix.isEmpty() && candidateParsed.suffix.isEmpty())
        return true;
    return QString::compare(candidateParsed.suffix, currentParsed.suffix,
                            Qt::CaseSensitive) > 0;
}

void UpdateChecker::checkForUpdates()
{
    if (m_checking)
        return;

    m_checking = true;
    m_lastCheckFailed = false;
    m_deadlineExpired = false;
    m_sourceIndex = -1;
    m_requestTimeout.stop();
    m_checkDeadline.start(kTotalCheckTimeoutMs);
    Q_EMIT stateChanged();
    requestNextSource();
}

void UpdateChecker::requestNextSource()
{
    // Prefer a manifest on the project's own download host so a release can be
    // published without waiting for a GitHub mirror cache. GitHub raw and the
    // Releases API are fallbacks for users who only publish on GitHub.
    static const Source sources[] = {
        Source::SelfHostedManifest,
        Source::GitHubManifest,
        Source::JsDelivrManifest,
        Source::GitHubRelease
    };
    constexpr int sourceCount = static_cast<int>(sizeof(sources) / sizeof(sources[0]));

    ++m_sourceIndex;
    if (m_deadlineExpired || m_sourceIndex >= sourceCount) {
        finishFailure();
        return;
    }

    m_currentSource = sources[m_sourceIndex];
    startRequest(m_currentSource);
}

void UpdateChecker::startRequest(Source source)
{
    if (m_deadlineExpired) {
        finishFailure();
        return;
    }

    QUrl url;
    switch (source) {
    case Source::SelfHostedManifest: {
        const QString overrideUrl = qEnvironmentVariable("DEEPIN_TOPBAR_UPDATE_MANIFEST").trimmed();
        url = QUrl(overrideUrl.isEmpty()
                   ? QStringLiteral("https://dl.opensp.top/latest.json")
                   : overrideUrl);
        break;
    }
    case Source::GitHubManifest:
        url = QUrl(QStringLiteral("https://raw.githubusercontent.com/sp-opentop/deepin-topbar/main/update.json"));
        break;
    case Source::JsDelivrManifest:
        url = QUrl(QStringLiteral("https://cdn.jsdelivr.net/gh/sp-opentop/deepin-topbar@main/update.json"));
        break;
    case Source::GitHubRelease:
        url = QUrl(QStringLiteral("https://api.github.com/repos/sp-opentop/deepin-topbar/releases/latest"));
        break;
    }
    if (url.isEmpty()) {
        finishFailure();
        return;
    }

    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("deepin-topbar/%1").arg(m_currentVersion));
    request.setRawHeader("Accept", "application/json, text/plain;q=0.9, */*;q=0.1");
    request.setAttribute(QNetworkRequest::CacheLoadControlAttribute,
                         QNetworkRequest::AlwaysNetwork);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);

    m_reply = m_network->get(request);
    connect(m_reply, &QNetworkReply::finished, this, &UpdateChecker::onReplyFinished);
    m_requestTimeout.start(kRequestTimeoutMs);
}

void UpdateChecker::onReplyFinished()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;

    m_requestTimeout.stop();
    if (reply != m_reply) {
        reply->deleteLater();
        return;
    }
    m_reply.clear();

    const QVariant statusAttribute = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute);
    const int statusCode = statusAttribute.isValid() ? statusAttribute.toInt() : 0;
    const QNetworkReply::NetworkError error = reply->error();
    const QByteArray data = reply->readAll();
    reply->deleteLater();

    if (error != QNetworkReply::NoError) {
        if (m_deadlineExpired) {
            finishFailure();
            return;
        }
        // This host may be unavailable because of a 404, a regional network
        // restriction or a temporary outage. Try the next source while the
        // overall check deadline is still running.
        requestNextSource();
        return;
    }

    if (statusCode != 0 && (statusCode < 200 || statusCode >= 300)) {
        requestNextSource();
        return;
    }

    Manifest manifest;
    if (!parseDocument(m_currentSource, data, &manifest)) {
        requestNextSource();
        return;
    }

    applyResult(manifest);
}

bool UpdateChecker::parseDocument(Source source, const QByteArray &data,
                                  Manifest *manifest) const
{
    if (!manifest)
        return false;

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject())
        return false;

    if (source == Source::GitHubRelease)
        return parseGitHubReleaseObject(document.object(), manifest);
    return parseManifestObject(document.object(), manifest);
}

bool UpdateChecker::parseManifestObject(const QJsonObject &object, Manifest *manifest)
{
    if (!manifest)
        return false;

    Manifest parsed;
    parsed.version = stripVersionPrefix(firstString(object, {
        QStringLiteral("version"),
        QStringLiteral("latestVersion"),
        QStringLiteral("tag_name")
    }));
    if (parsed.version.isEmpty())
        return false;

    parsed.notes = firstString(object, {
        QStringLiteral("notes"),
        QStringLiteral("releaseNotes"),
        QStringLiteral("body")
    }).trimmed();
    parsed.downloadUrl = sanitizedUrl(firstString(object, {
        QStringLiteral("downloadUrl"),
        QStringLiteral("download_url"),
        QStringLiteral("url")
    }));
    parsed.releaseUrl = sanitizedUrl(firstString(object, {
        QStringLiteral("releaseUrl"),
        QStringLiteral("release_url"),
        QStringLiteral("html_url")
    }));

    if (parsed.downloadUrl.isEmpty())
        parsed.downloadUrl = parsed.releaseUrl;
    if (parsed.downloadUrl.isEmpty() && parsed.releaseUrl.isEmpty()) {
        parsed.releaseUrl = QString::fromLatin1(kProjectUrl);
        parsed.downloadUrl = parsed.releaseUrl;
    }

    *manifest = parsed;
    return true;
}

bool UpdateChecker::parseGitHubReleaseObject(const QJsonObject &object, Manifest *manifest)
{
    if (!manifest)
        return false;

    Manifest parsed;
    parsed.version = stripVersionPrefix(firstString(object, {
        QStringLiteral("tag_name"),
        QStringLiteral("name")
    }));
    if (parsed.version.isEmpty())
        return false;

    parsed.notes = object.value(QStringLiteral("body")).toString().trimmed();
    parsed.releaseUrl = sanitizedUrl(object.value(QStringLiteral("html_url")).toString());
    parsed.downloadUrl = sanitizedUrl(debUrlFromAssets(object.value(QStringLiteral("assets")).toArray()));
    if (parsed.downloadUrl.isEmpty())
        parsed.downloadUrl = parsed.releaseUrl;
    if (parsed.downloadUrl.isEmpty() && parsed.releaseUrl.isEmpty()) {
        parsed.releaseUrl = QString::fromLatin1(kProjectUrl);
        parsed.downloadUrl = parsed.releaseUrl;
    }

    *manifest = parsed;
    return true;
}

QString UpdateChecker::firstString(const QJsonObject &object, const QStringList &keys)
{
    for (const QString &key : keys) {
        const QJsonValue value = object.value(key);
        if (value.isString()) {
            const QString text = value.toString().trimmed();
            if (!text.isEmpty())
                return text;
        }
    }
    return {};
}

QString UpdateChecker::sanitizedUrl(const QString &value)
{
    const QString trimmed = value.trimmed();
    if (trimmed.isEmpty())
        return {};
    const QUrl url(trimmed);
    if (!url.isValid())
        return {};
    const QString scheme = url.scheme().toLower();
    if (scheme != QStringLiteral("https") && scheme != QStringLiteral("http"))
        return {};
    return url.toString();
}

QString UpdateChecker::stripVersionPrefix(QString version)
{
    version = version.trimmed();
    if (version.size() > 1
        && (version.at(0) == QLatin1Char('v') || version.at(0) == QLatin1Char('V'))
        && version.at(1).isDigit()) {
        version.remove(0, 1);
    }
    return version;
}

void UpdateChecker::applyResult(const Manifest &manifest)
{
    m_checkDeadline.stop();
    m_hasChecked = true;
    m_lastCheckFailed = false;
    m_latestVersion = stripVersionPrefix(manifest.version);
    m_releaseNotes = manifest.notes;
    m_downloadUrl = manifest.downloadUrl;
    m_releaseUrl = manifest.releaseUrl.isEmpty()
                   ? QString::fromLatin1(kProjectUrl) : manifest.releaseUrl;
    m_updateAvailable = isNewerVersion(m_currentVersion, m_latestVersion);
    m_checking = false;

    if (m_updateAvailable) {
        qInfo() << "UpdateChecker: update available:"
                << m_latestVersion << "current:" << m_currentVersion;
    } else {
        qInfo() << "UpdateChecker: current version is up to date:" << m_currentVersion;
    }

    Q_EMIT stateChanged();
    scheduleNextAutoCheck();
}

void UpdateChecker::finishFailure()
{
    m_checkDeadline.stop();
    m_hasChecked = true;
    m_lastCheckFailed = true;
    m_checking = false;
    qWarning() << "UpdateChecker: failed to fetch update information";
    Q_EMIT stateChanged();
    scheduleNextAutoCheck();
}

void UpdateChecker::scheduleNextAutoCheck()
{
    m_autoCheckTimer.stop();
    if (!m_started || !m_autoCheckEnabled)
        return;
    m_autoCheckTimer.start(m_lastCheckFailed ? kRetryCheckIntervalMs
                                             : kPeriodicCheckIntervalMs);
}

void UpdateChecker::openDownloadPage()
{
    QString target = m_downloadUrl;
    if (target.isEmpty())
        target = m_releaseUrl;
    if (target.isEmpty())
        target = QString::fromLatin1(kProjectUrl);
    QDesktopServices::openUrl(QUrl(target));
}
