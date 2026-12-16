// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#include "appidentity.h"

#include <QDir>
#include <QFile>
#include <QImage>
#include <QTemporaryDir>
#include <QTest>

using namespace AppIdentity;

class TestAppIdentity final : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void exactDesktopId();
    void suffixAndCasingVariants();
    void startupWmClassMatch();
    void unknownIdFallsBackToName();
    void iconFromAbsolutePath();

private:
    QTemporaryDir m_dataDir;
    QString m_appsDir;
};

void TestAppIdentity::initTestCase()
{
    QVERIFY(m_dataDir.isValid());
    m_appsDir = m_dataDir.filePath(QStringLiteral("applications"));
    QVERIFY(QDir().mkpath(m_appsDir));

    // Resolve uses QStandardPaths::ApplicationsLocation which follows
    // XDG_DATA_HOME, so point it at the temp dir before any lookup.
    qputenv("XDG_DATA_HOME", m_dataDir.path().toUtf8());
    // Defensive dirs from the implementation stay harmless in tests.

    const QString desktop = QStringLiteral(
        "[Desktop Entry]\n"
        "Type=Application\n"
        "Name=测试编辑器\n"
        "Icon=%1\n"
        "Exec=/usr/bin/test-editor\n"
        "StartupWMClass=TestEditor\n").arg(m_dataDir.filePath("icon.png"));

    QFile file(m_appsDir + QStringLiteral("/test-editor.desktop"));
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Text));
    QVERIFY(file.write(desktop.toUtf8()) > 0);

    QImage image(8, 8, QImage::Format_ARGB32);
    image.fill(Qt::magenta);
    QVERIFY(image.save(m_dataDir.filePath(QStringLiteral("icon.png")), "PNG"));
}

void TestAppIdentity::exactDesktopId()
{
    const Identity identity = resolve(QStringLiteral("test-editor.desktop"));
    QCOMPARE(identity.name, QStringLiteral("测试编辑器"));
    QVERIFY2(identity.iconDataUrl.startsWith("data:image/png;base64,"),
             identity.iconDataUrl.left(32).toUtf8().constData());
}

void TestAppIdentity::suffixAndCasingVariants()
{
    QCOMPARE(resolve(QStringLiteral("test-editor")).name,
             QStringLiteral("测试编辑器"));
    QCOMPARE(resolve(QStringLiteral("Test-Editor.desktop")).name,
             QStringLiteral("测试编辑器"));
}

void TestAppIdentity::startupWmClassMatch()
{
    QCOMPARE(resolve(QStringLiteral("TestEditor")).name,
             QStringLiteral("测试编辑器"));
}

void TestAppIdentity::unknownIdFallsBackToName()
{
    const Identity identity = resolve(QStringLiteral("no-such-app-xyz"));
    QCOMPARE(identity.name, QStringLiteral("no-such-app-xyz"));
    QVERIFY(identity.iconDataUrl.isEmpty());
}

void TestAppIdentity::iconFromAbsolutePath()
{
    const QString url = iconToDataUrl(m_dataDir.filePath(QStringLiteral("icon.png")));
    QVERIFY2(url.startsWith("data:image/png;base64,"),
             url.left(32).toUtf8().constData());
    QVERIFY(url.size() > 32);
}

QTEST_MAIN(TestAppIdentity)
#include "test_appidentity.moc"
