// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#include "appidentity.h"

#include <QBuffer>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QImage>
#include <QIcon>
#include <QLocale>
#include <QSettings>
#include <QStandardPaths>

namespace AppIdentity
{

namespace
{

QStringList applicationDirectories()
{
    QStringList dirs = QStandardPaths::standardLocations(
        QStandardPaths::ApplicationsLocation);
    // QStandardPaths normally includes these already; add defensively so the
    // lookup behaves the same under unusual XDG_DATA_* environments.
    dirs << QStringLiteral("/usr/share/applications")
         << QStringLiteral("/usr/local/share/applications");
    dirs.removeAll(QString());
    dirs.removeDuplicates();
    return dirs;
}

QString stripDesktopSuffix(QString id)
{
    if (id.endsWith(QLatin1String(".desktop"), Qt::CaseInsensitive))
        id.chop(8);
    return id;
}

QHash<QString, QString> &startupWmClassCache()
{
    static QHash<QString, QString> cache;
    static bool populated = false;
    if (!populated) {
        populated = true;
        const QStringList dirs = applicationDirectories();
        for (const QString &dirPath : dirs) {
            const QDir dir(dirPath);
            // Desktop ids may mirror the directory hierarchy ("app/foo.desktop").
            const auto entries = dir.entryInfoList(QDir::Files | QDir::Readable);
            for (const QFileInfo &fi : entries) {
                if (cache.contains(fi.fileName()))
                    continue;
                QSettings desktop(fi.absoluteFilePath(), QSettings::IniFormat);
                desktop.beginGroup(QStringLiteral("Desktop Entry"));
                const QString wmClass = desktop.value(
                    QStringLiteral("StartupWMClass")).toString();
                desktop.endGroup();
                if (!wmClass.isEmpty())
                    cache.insert(wmClass, fi.absoluteFilePath());
            }
        }
    }
    return cache;
}

QString localizedDesktopName(QSettings &desktop)
{
    desktop.beginGroup(QStringLiteral("Desktop Entry"));
    const QString localeKey = QLocale::system().name(); // e.g. zh_CN
    QString name = desktop.value(QStringLiteral("Name[%1]").arg(localeKey)).toString();
    if (name.isEmpty()) {
        const QString lang = QLocale::system().uiLanguages().value(0); // e.g. zh-CN
        if (!lang.isEmpty())
            name = desktop.value(QStringLiteral("Name[%1]").arg(lang)).toString();
    }
    if (name.isEmpty())
        name = desktop.value(QStringLiteral("Name")).toString();
    desktop.endGroup();
    return name;
}

} // namespace

QString findDesktopFile(const QString &appId)
{
    if (appId.isEmpty())
        return QString();

    const QString bare = stripDesktopSuffix(appId);
    const QStringList dirs = applicationDirectories();

    // 1) exact / lowercase / suffix-variant id match
    const QStringList idCandidates = {
        appId,
        bare + QStringLiteral(".desktop"),
        bare.toLower() + QStringLiteral(".desktop"),
        appId.toLower(),
    };
    for (const QString &candidate : idCandidates) {
        for (const QString &dirPath : dirs) {
            const QString path = dirPath + QLatin1Char('/') + candidate;
            if (QFileInfo::exists(path))
                return path;
        }
    }

    // 2) StartupWMClass scan (cached)
    const QHash<QString, QString> &wmClasses = startupWmClassCache();
    for (const QString &wm : { appId, bare, appId.toLower(), bare.toLower() }) {
        const auto it = wmClasses.constFind(wm);
        if (it != wmClasses.cend())
            return it.value();
    }

    return QString();
}

QString iconToDataUrl(const QString &iconName)
{
    if (iconName.isEmpty())
        return QString();

    QImage image;
    if (QFileInfo::exists(iconName) && QDir::isAbsolutePath(iconName)) {
        image = QImage(iconName);
    } else if (QIcon::hasThemeIcon(iconName)) {
        // NB: fromTheme alone can return a non-null fallback icon for
        // unknown names on some themes; gate on hasThemeIcon instead.
        image = QIcon::fromTheme(iconName).pixmap(64, 64).toImage();
    }
    if (image.isNull())
        return QString();

    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return QStringLiteral("data:image/png;base64,")
        + QLatin1String(buffer.data().toBase64());
}

Identity resolve(const QString &appId)
{
    Identity identity;
    identity.name = appId;

    const QString desktopPath = findDesktopFile(appId);
    if (!desktopPath.isEmpty()) {
        QSettings desktop(desktopPath, QSettings::IniFormat);
        const QString name = localizedDesktopName(desktop);
        if (!name.isEmpty())
            identity.name = name;

        desktop.beginGroup(QStringLiteral("Desktop Entry"));
        const QString iconName = desktop.value(QStringLiteral("Icon")).toString();
        desktop.endGroup();
        identity.iconDataUrl = iconToDataUrl(iconName);
    }

    // Theme fallback by the raw id (mirrors iconDataForTheme in X11 backend).
    if (identity.iconDataUrl.isEmpty()) {
        QString fallback = appId;
        if (!QFileInfo::exists(fallback))
            fallback = stripDesktopSuffix(appId).toLower();
        identity.iconDataUrl = iconToDataUrl(fallback);
    }

    return identity;
}

} // namespace AppIdentity
