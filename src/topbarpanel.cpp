// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#include "topbarpanel.h"
#include "topbartextitem.h"

#include "lunarcalendar.h"
#include "systemactions.h"
#include "x11screenmetrics.h"

#include "pluginfactory.h"

#include <DConfig>
#include <DGuiApplicationHelper>

#include <QColor>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#include <QDateTime>
#include <QDebug>
#include <QMetaType>
#include <QStringList>
#include <QTime>

using Dtk::Core::DConfig;
DGUI_USE_NAMESPACE

namespace {

constexpr int kDefaultPanelHeight = 30;
constexpr int kMinPanelHeight = 20;
constexpr int kMaxPanelHeight = 96;
constexpr int kDefaultFontSize = 12;
constexpr int kMinFontSize = 9;
constexpr int kMaxFontSize = 22;
constexpr qreal kDefaultOpacity = 0.82;
constexpr qreal kMinOpacity = 0.15;
constexpr qreal kMaxOpacity = 1.0;
constexpr auto kDefaultColor = "#111318";
constexpr qreal kMinDockOpacity = 0.2;

constexpr auto kConfigAppId = "org.deepin.dde.shell";
constexpr auto kConfigId = "org.deepin.ds.topbar";
constexpr auto kAppearanceService = "org.deepin.dde.Appearance1";
constexpr auto kAppearancePath = "/org/deepin/dde/Appearance1";
constexpr auto kAppearanceInterface = "org.deepin.dde.Appearance1";
constexpr auto kDBusPropertiesInterface = "org.freedesktop.DBus.Properties";

qreal dbusNumber(const QVariant &value)
{
    QVariant scalar = value;
    if (scalar.typeId() == qMetaTypeId<QDBusVariant>())
        scalar = scalar.value<QDBusVariant>().variant();
    bool ok = false;
    const qreal number = scalar.toDouble(&ok);
    return ok ? number : -1.0;
}

QString dbusString(const QVariant &value)
{
    QVariant scalar = value;
    if (scalar.typeId() == qMetaTypeId<QDBusVariant>())
        scalar = scalar.value<QDBusVariant>().variant();
    return scalar.toString();
}

QStringList stringListFromVariant(const QVariant &value)
{
    if (value.typeId() == QMetaType::QStringList)
        return value.toStringList();
    if (value.typeId() == QMetaType::QVariantList) {
        QStringList result;
        const QVariantList list = value.toList();
        result.reserve(list.size());
        for (const QVariant &entry : list)
            result.append(entry.toString());
        return result;
    }
    return value.toStringList();
}

} // namespace

TopbarPanel::TopbarPanel(QObject *parent)
    : DPanel(parent)
{
    static const int textItemType = qmlRegisterType<TopbarTextItem>(
            "org.deepin.topbar", 1, 0, "TopbarText");
    Q_UNUSED(textItemType);

    m_windowTracker = new X11WindowTracker(this);
    m_chromiumTabProvider = new ChromiumTabProvider(m_windowTracker, this);
    m_systemStatus = new SystemStatus(this);
    m_trayClient = new StatusNotifierClient(this);
    m_updateChecker = new UpdateChecker(version(), this);
    m_currentUserName = SystemActions::currentUserDisplayName();

    m_clockTimer.setSingleShot(true);
    m_configSaveTimer.setSingleShot(true);
    m_configSaveTimer.setInterval(250);

    connect(&m_clockTimer, &QTimer::timeout, this, [this]() {
        updateClock();
        scheduleNextClockTick();
    });
    connect(&m_configSaveTimer, &QTimer::timeout, this, &TopbarPanel::flushConfigWrites);
}

bool TopbarPanel::load()
{
    return DPanel::load();
}

bool TopbarPanel::init()
{
    DPanel::init();

    loadConfig();
    initAppearanceTracking();
    updateClock();
    scheduleNextClockTick();
    m_windowTracker->start();
    m_chromiumTabProvider->start();
    m_systemStatus->start();
    m_trayClient->start();
    m_updateChecker->start();

    connect(this, &DApplet::rootObjectChanged, this, [this]() {
        if (!rootObject() || !window()) {
            qWarning() << "TopbarPanel: root object or panel window is not ready";
            return;
        }
        qInfo() << "TopbarPanel: DDE Shell panel loaded";
    });


    return true;
}

QString TopbarPanel::foregroundColor() const
{
    return materialThemeDark() ? QStringLiteral("#ffffff") : QStringLiteral("#1b1c22");
}

bool TopbarPanel::materialThemeDark() const
{
    if (m_syncDockAppearance && m_systemThemeKnown)
        return m_systemDarkTheme;

    const QColor color(m_backgroundColor);
    if (!color.isValid())
        return true;
    const qreal luminance = 0.2126 * color.redF()
                          + 0.7152 * color.greenF()
                          + 0.0722 * color.blueF();
    return luminance < 0.55;
}

QColor TopbarPanel::effectiveBackgroundColor() const
{
    if (!m_syncDockAppearance)
        return QColor(m_backgroundColor);

    // Match the light/dark substrate used by Dock's StyledBehindWindowBlur
    // blendColor so both surfaces share the same colour and transparency.
    return materialThemeDark() ? QColor(10, 10, 10)
                               : QColor(235, 235, 235);
}

qreal TopbarPanel::effectiveOpacity() const
{
    // Follow the exact alpha Dock uses for its blendColor, so both surfaces
    // become equally transparent when the system opacity slider changes.
    // updateSystemOpacity() already clamps the value to the Dock range.
    if (m_syncDockAppearance && m_systemOpacityAvailable)
        return m_systemOpacity;
    return m_opacity;
}

void TopbarPanel::initAppearanceTracking()
{
    refreshSystemTheme();
    if (auto *helper = DGuiApplicationHelper::instance()) {
        connect(helper, &DGuiApplicationHelper::themeTypeChanged, this,
                [this](DGuiApplicationHelper::ColorType) { refreshSystemTheme(); });
    }

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        updateSystemOpacity(-1.0);
        updateAppearanceTheme(QString());
        return;
    }

    auto *watcher = new QDBusServiceWatcher(
        QString::fromLatin1(kAppearanceService), bus,
        QDBusServiceWatcher::WatchForRegistration
            | QDBusServiceWatcher::WatchForUnregistration,
        this);
    connect(watcher, &QDBusServiceWatcher::serviceRegistered, this,
            [this](const QString &) { refreshSystemAppearance(); });
    connect(watcher, &QDBusServiceWatcher::serviceUnregistered, this,
            [this](const QString &) {
                updateSystemOpacity(-1.0);
                updateAppearanceTheme(QString());
            });

    const bool propertiesConnected = bus.connect(
        QString(), QString::fromLatin1(kAppearancePath),
        QString::fromLatin1(kDBusPropertiesInterface),
        QStringLiteral("PropertiesChanged"), QStringLiteral("sa{sv}as"),
        this, SLOT(onAppearancePropertiesChanged(QString,QVariantMap,QStringList)));
    if (!propertiesConnected) {
        qWarning() << "TopbarPanel: failed to watch Appearance property changes";
    }

    // Appearance1 also exposes a Changed(type, value) signal. Subscribe to it
    // as a safety net so theme switches are noticed even if a property update
    // is delayed or only announced through that signal.
    bus.connect(
        QString(), QString::fromLatin1(kAppearancePath),
        QString::fromLatin1(kAppearanceInterface),
        QStringLiteral("Changed"), QStringLiteral("ss"),
        this, SLOT(onAppearanceChanged(QString,QString)));

    refreshSystemAppearance();
}

void TopbarPanel::refreshSystemAppearance()
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        updateSystemOpacity(-1.0);
        updateAppearanceTheme(QString());
        return;
    }

    const auto readProperty = [&bus](const char *property) -> QVariant {
        QDBusMessage request = QDBusMessage::createMethodCall(
            QString::fromLatin1(kAppearanceService),
            QString::fromLatin1(kAppearancePath),
            QString::fromLatin1(kDBusPropertiesInterface),
            QStringLiteral("Get"));
        request << QString::fromLatin1(kAppearanceInterface)
                << QString::fromLatin1(property);
        const QDBusMessage reply = bus.call(request, QDBus::Block, 1000);
        if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty())
            return QVariant();
        return reply.arguments().constFirst();
    };

    const QVariant opacityReply = readProperty("Opacity");
    updateSystemOpacity(opacityReply.isValid() ? dbusNumber(opacityReply) : -1.0);

    const QVariant themeReply = readProperty("GlobalTheme");
    updateAppearanceTheme(themeReply.isValid() ? dbusString(themeReply) : QString());
}

void TopbarPanel::updateSystemOpacity(qreal opacity)
{
    const bool available = opacity >= 0.0;
    const qreal normalized = available
        ? qBound(kMinDockOpacity, opacity, 1.0)
        : -1.0;
    if (m_systemOpacityAvailable == available
        && (!available || qFuzzyCompare(m_systemOpacity, normalized))) {
        return;
    }

    const qreal previousEffective = effectiveOpacity();
    m_systemOpacity = normalized;
    m_systemOpacityAvailable = available;
    Q_EMIT systemOpacityChanged();
    if (m_syncDockAppearance && !qFuzzyCompare(previousEffective, effectiveOpacity()))
        Q_EMIT effectiveOpacityChanged();
}

void TopbarPanel::updateAppearanceTheme(const QString &themeName)
{
    const QString theme = themeName.trimmed();
    const QString lower = theme.toLower();
    const bool known = lower.endsWith(QLatin1String(".dark"))
                    || lower.endsWith(QLatin1String(".light"))
                    || lower.contains(QLatin1String("dark"))
                    || lower.contains(QLatin1String("light"));
    const bool dark = lower.contains(QLatin1String("dark"));

    if (m_appearanceTheme == theme && m_appearanceThemeKnown == known
        && m_appearanceDarkTheme == dark) {
        return;
    }

    m_appearanceTheme = theme;
    m_appearanceThemeKnown = known;
    m_appearanceDarkTheme = dark;
    refreshSystemTheme();
}

void TopbarPanel::refreshSystemTheme()
{
    bool known = false;
    bool dark = false;

    // Appearance1's GlobalTheme (for example "custom.light" / "custom.dark")
    // is the authoritative desktop light/dark mode. DGuiApplicationHelper can
    // stay on a stale value in long-lived or development instances, so prefer
    // the explicit theme name and only fall back to DTK when it is ambiguous.
    if (m_appearanceThemeKnown) {
        known = true;
        dark = m_appearanceDarkTheme;
    } else if (auto *helper = DGuiApplicationHelper::instance()) {
        const auto type = helper->themeType();
        known = type == DGuiApplicationHelper::LightType
             || type == DGuiApplicationHelper::DarkType;
        dark = type == DGuiApplicationHelper::DarkType;
    }

    if (m_systemThemeKnown == known && m_systemDarkTheme == dark)
        return;

    m_systemThemeKnown = known;
    m_systemDarkTheme = dark;
    if (m_syncDockAppearance) {
        Q_EMIT foregroundColorChanged();
        Q_EMIT effectiveAppearanceChanged();
    }
}

void TopbarPanel::onAppearancePropertiesChanged(
    const QString &interfaceName,
    const QVariantMap &changedProperties,
    const QStringList &invalidatedProperties)
{
    if (interfaceName != QLatin1String(kAppearanceInterface))
        return;

    const QString opacityKey = QStringLiteral("Opacity");
    const QString themeKey = QStringLiteral("GlobalTheme");
    bool needsRefresh = false;

    if (changedProperties.contains(opacityKey)) {
        updateSystemOpacity(dbusNumber(changedProperties.value(opacityKey)));
    } else if (invalidatedProperties.contains(opacityKey)) {
        needsRefresh = true;
    }

    if (changedProperties.contains(themeKey)) {
        updateAppearanceTheme(dbusString(changedProperties.value(themeKey)));
    } else if (invalidatedProperties.contains(themeKey)) {
        needsRefresh = true;
    }

    if (needsRefresh)
        refreshSystemAppearance();
}

void TopbarPanel::onAppearanceChanged(const QString &type, const QString &value)
{
    Q_UNUSED(value)

    const QString key = type.trimmed().toLower();
    if (key != QLatin1String("theme")
        && key != QLatin1String("globaltheme")
        && key != QLatin1String("theme-auto")
        && key != QLatin1String("opacity")) {
        return;
    }

    // The exported properties can settle just after the Changed signal, so
    // re-read them once the event loop has processed the change.
    QTimer::singleShot(150, this, [this]() { refreshSystemAppearance(); });
}

bool TopbarPanel::configAvailable() const
{
    return m_config && m_config->isValid();
}

int TopbarPanel::horizontalOverscan(const QString &screenName,
                                    int logicalWidth,
                                    qreal dpr) const
{
    return X11ScreenMetrics::logicalOverscan(screenName, logicalWidth, dpr);
}

QString TopbarPanel::normalizeColor(const QString &value)
{
    if (value.size() == 7 && value.startsWith(QLatin1Char('#'))) {
        const QColor color(value);
        if (color.isValid())
            return color.name(QColor::HexRgb);
    }
    return QString::fromLatin1(kDefaultColor);
}

QStringList TopbarPanel::normalizeTrayOrder(const QStringList &order)
{
    QStringList normalized;
    normalized.reserve(order.size());
    for (const QString &entry : order) {
        const QString key = entry.trimmed();
        if (!key.isEmpty() && !normalized.contains(key))
            normalized.append(key);
    }
    return normalized;
}

void TopbarPanel::loadConfig()
{
    m_config = DConfig::create(QString::fromLatin1(kConfigAppId),
                               QString::fromLatin1(kConfigId),
                               QString(),
                               this);
    if (m_config && m_config->isValid()) {
        connect(m_config, &DConfig::valueChanged,
                this, &TopbarPanel::onConfigValueChanged);
    } else {
        // Drop an invalid handle so later reads/writes do not repeatedly query
        // DConfig and emit the same warning once per property.
        delete m_config;
        m_config = nullptr;
        qWarning() << "TopbarPanel: DConfig is unavailable; settings will stay in memory";
    }

    const auto read = [this](const char *key, const QVariant &fallback) {
        if (!m_config || !m_config->isValid())
            return fallback;
        return m_config->value(QString::fromLatin1(key), fallback);
    };

    const int storedHeight = read("height", kDefaultPanelHeight).toInt();
    const QString storedColor = read("color", QString::fromLatin1(kDefaultColor)).toString();
    const qreal storedOpacity = read("opacity", kDefaultOpacity).toDouble();
    const bool syncDockConfigAvailable = m_config && m_config->isValid()
        && m_config->keyList().contains(QStringLiteral("syncDockAppearance"));
    const bool storedSyncDockAppearance = syncDockConfigAvailable
        ? read("syncDockAppearance", true).toBool()
        : true;
    const bool storedGlassEffect = read("glassEffect", true).toBool();
    const int storedFontSize = read("fontSize", kDefaultFontSize).toInt();
    const bool storedShowSeconds = read("showSeconds", false).toBool();
    const bool autoCheckConfigAvailable = m_config && m_config->isValid()
        && m_config->keyList().contains(QStringLiteral("autoCheckUpdates"));
    const bool storedAutoCheckUpdates = autoCheckConfigAvailable
        ? read("autoCheckUpdates", true).toBool()
        : true;
    const bool legacyDefaults = storedHeight == 30
                             && storedColor.compare(QStringLiteral("#16171e"), Qt::CaseInsensitive) == 0
                             && qFuzzyCompare(storedOpacity, 0.62)
                             && storedFontSize == 13
                             && storedShowSeconds;

    m_loadingConfig = true;
    setPanelHeight(storedHeight);
    setBackgroundColor(storedColor);
    setOpacity(storedOpacity);
    setSyncDockAppearance(storedSyncDockAppearance);
    setGlassEffect(storedGlassEffect);
    setFontSize(storedFontSize);
    setShowDate(read("showDate", true).toBool());
    setShowWeekday(read("showWeekday", true).toBool());
    setShowSeconds(storedShowSeconds);
    setClock24Hour(read("clock24Hour", true).toBool());
    setReserveSpace(read("reserveSpace", true).toBool());
    setAutoHide(read("autoHide", false).toBool());
    setAutoCheckUpdates(storedAutoCheckUpdates);
    setTrayCollapsed(read("trayCollapsed", false).toBool());
    applyTrayConfig();
    m_loadingConfig = false;

    // Migrate configurations that still hold the old 2.1 defaults so the new
    // macOS-style menu bar is visible without requiring a manual reset.
    if (legacyDefaults) {
        setPanelHeight(kDefaultPanelHeight);
        setBackgroundColor(QString::fromLatin1(kDefaultColor));
        setOpacity(kDefaultOpacity);
        setGlassEffect(true);
        setFontSize(kDefaultFontSize);
        setShowSeconds(false);
    }

    Q_EMIT configAvailabilityChanged();
}

void TopbarPanel::applyDefaults()
{
    setPanelHeight(kDefaultPanelHeight);
    setBackgroundColor(QString::fromLatin1(kDefaultColor));
    setOpacity(kDefaultOpacity);
    setSyncDockAppearance(true);
    setGlassEffect(true);
    setFontSize(kDefaultFontSize);
    setShowDate(true);
    setShowWeekday(true);
    setShowSeconds(false);
    setClock24Hour(true);
    setReserveSpace(true);
    setAutoHide(false);
    setAutoCheckUpdates(true);
    setTrayCollapsed(false);
    if (!m_trayOrder.isEmpty() || m_trayResidentCount != 3) {
        m_trayOrder.clear();
        m_trayResidentCount = 3;
        Q_EMIT trayLayoutChanged();
    }
}

void TopbarPanel::applyTrayConfig()
{
    const auto read = [this](const QString &key, const QVariant &fallback) {
        if (!m_config || !m_config->isValid())
            return fallback;
        return m_config->value(key, fallback);
    };
    const QStringList order = normalizeTrayOrder(
        stringListFromVariant(read(QStringLiteral("trayOrder"), QStringList())));
    int residentCount = read(QStringLiteral("trayResidentCount"), 3).toInt();
    if (!order.isEmpty())
        residentCount = qBound(0, residentCount, order.size());
    else
        residentCount = qMax(0, residentCount);

    if (m_trayOrder == order && m_trayResidentCount == residentCount)
        return;
    m_trayOrder = order;
    m_trayResidentCount = residentCount;
    Q_EMIT trayLayoutChanged();
}

void TopbarPanel::queueConfigWrite(const QString &key, const QVariant &value)
{
    if (m_loadingConfig || !m_config || !m_config->isValid())
        return;
    if (!m_config->keyList().contains(key))
        return;
    m_pendingConfig.insert(key, value);
    m_configSaveTimer.start();
}

void TopbarPanel::flushConfigWrites()
{
    if (!m_config || !m_config->isValid()) {
        m_pendingConfig.clear();
        return;
    }

    const QHash<QString, QVariant> pending = m_pendingConfig;
    m_pendingConfig.clear();
    for (auto it = pending.constBegin(); it != pending.constEnd(); ++it)
        m_config->setValue(it.key(), it.value());
}

void TopbarPanel::onConfigValueChanged(const QString &key)
{
    if (!m_config || !m_config->isValid())
        return;

    const QVariant value = m_config->value(key);
    if (!value.isValid())
        return;

    if (key == QStringLiteral("height"))
        setPanelHeight(value.toInt());
    else if (key == QStringLiteral("color"))
        setBackgroundColor(value.toString());
    else if (key == QStringLiteral("opacity"))
        setOpacity(value.toDouble());
    else if (key == QStringLiteral("syncDockAppearance"))
        setSyncDockAppearance(value.toBool());
    else if (key == QStringLiteral("glassEffect"))
        setGlassEffect(value.toBool());
    else if (key == QStringLiteral("fontSize"))
        setFontSize(value.toInt());
    else if (key == QStringLiteral("showDate"))
        setShowDate(value.toBool());
    else if (key == QStringLiteral("showWeekday"))
        setShowWeekday(value.toBool());
    else if (key == QStringLiteral("showSeconds"))
        setShowSeconds(value.toBool());
    else if (key == QStringLiteral("clock24Hour"))
        setClock24Hour(value.toBool());
    else if (key == QStringLiteral("reserveSpace"))
        setReserveSpace(value.toBool());
    else if (key == QStringLiteral("autoHide"))
        setAutoHide(value.toBool());
    else if (key == QStringLiteral("autoCheckUpdates"))
        setAutoCheckUpdates(value.toBool());
    else if (key == QStringLiteral("trayCollapsed"))
        setTrayCollapsed(value.toBool());
    else if (key == QStringLiteral("trayOrder")
             || key == QStringLiteral("trayResidentCount")) {
        applyTrayConfig();
    }
}

void TopbarPanel::setPanelHeight(int value)
{
    value = qBound(kMinPanelHeight, value, kMaxPanelHeight);
    if (m_panelHeight == value)
        return;
    m_panelHeight = value;
    Q_EMIT panelHeightChanged();
    queueConfigWrite(QStringLiteral("height"), value);
}

void TopbarPanel::setBackgroundColor(const QString &value)
{
    const QString normalized = normalizeColor(value);
    if (m_backgroundColor == normalized)
        return;

    const bool previousDark = materialThemeDark();
    const QColor previousEffective = effectiveBackgroundColor();
    m_backgroundColor = normalized;
    Q_EMIT backgroundColorChanged();
    if (previousDark != materialThemeDark())
        Q_EMIT foregroundColorChanged();
    if (previousEffective != effectiveBackgroundColor())
        Q_EMIT effectiveAppearanceChanged();
    queueConfigWrite(QStringLiteral("color"), normalized);
}

void TopbarPanel::setOpacity(qreal value)
{
    value = qBound(kMinOpacity, value, kMaxOpacity);
    if (qFuzzyCompare(m_opacity, value))
        return;

    const qreal previousEffective = effectiveOpacity();
    m_opacity = value;
    Q_EMIT opacityChanged();
    if (!qFuzzyCompare(previousEffective, effectiveOpacity()))
        Q_EMIT effectiveOpacityChanged();
    queueConfigWrite(QStringLiteral("opacity"), value);
}

void TopbarPanel::setSyncDockAppearance(bool value)
{
    if (m_syncDockAppearance == value)
        return;

    const bool previousDark = materialThemeDark();
    const QColor previousColor = effectiveBackgroundColor();
    const qreal previousOpacity = effectiveOpacity();
    m_syncDockAppearance = value;
    Q_EMIT syncDockAppearanceChanged();
    if (previousDark != materialThemeDark())
        Q_EMIT foregroundColorChanged();
    if (previousColor != effectiveBackgroundColor())
        Q_EMIT effectiveAppearanceChanged();
    if (!qFuzzyCompare(previousOpacity, effectiveOpacity()))
        Q_EMIT effectiveOpacityChanged();
    queueConfigWrite(QStringLiteral("syncDockAppearance"), value);
}

void TopbarPanel::setGlassEffect(bool value)
{
    if (m_glassEffect == value)
        return;
    m_glassEffect = value;
    Q_EMIT glassEffectChanged();
    queueConfigWrite(QStringLiteral("glassEffect"), value);
}

void TopbarPanel::setFontSize(int value)
{
    value = qBound(kMinFontSize, value, kMaxFontSize);
    if (m_fontSize == value)
        return;
    m_fontSize = value;
    Q_EMIT fontSizeChanged();
    updateClock();
    queueConfigWrite(QStringLiteral("fontSize"), value);
}

void TopbarPanel::setShowDate(bool value)
{
    if (m_showDate == value)
        return;
    m_showDate = value;
    Q_EMIT showDateChanged();
    updateClock();
    queueConfigWrite(QStringLiteral("showDate"), value);
}

void TopbarPanel::setShowWeekday(bool value)
{
    if (m_showWeekday == value)
        return;
    m_showWeekday = value;
    Q_EMIT showWeekdayChanged();
    updateClock();
    queueConfigWrite(QStringLiteral("showWeekday"), value);
}

void TopbarPanel::setShowSeconds(bool value)
{
    if (m_showSeconds == value)
        return;
    m_showSeconds = value;
    Q_EMIT showSecondsChanged();
    updateClock();
    scheduleNextClockTick();
    queueConfigWrite(QStringLiteral("showSeconds"), value);
}

void TopbarPanel::setClock24Hour(bool value)
{
    if (m_clock24Hour == value)
        return;
    m_clock24Hour = value;
    Q_EMIT clock24HourChanged();
    updateClock();
    queueConfigWrite(QStringLiteral("clock24Hour"), value);
}

void TopbarPanel::setReserveSpace(bool value)
{
    if (m_reserveSpace == value)
        return;
    m_reserveSpace = value;
    Q_EMIT reserveSpaceChanged();
    queueConfigWrite(QStringLiteral("reserveSpace"), value);
}

void TopbarPanel::setAutoHide(bool value)
{
    if (m_autoHide == value)
        return;
    m_autoHide = value;
    Q_EMIT autoHideChanged();
    queueConfigWrite(QStringLiteral("autoHide"), value);
}

void TopbarPanel::setAutoCheckUpdates(bool value)
{
    if (m_autoCheckUpdates == value)
        return;
    m_autoCheckUpdates = value;
    if (m_updateChecker)
        m_updateChecker->setAutoCheckEnabled(value);
    Q_EMIT autoCheckUpdatesChanged();
    queueConfigWrite(QStringLiteral("autoCheckUpdates"), value);
}

void TopbarPanel::setTrayCollapsed(bool value)
{
    if (m_trayCollapsed == value)
        return;
    m_trayCollapsed = value;
    Q_EMIT trayCollapsedChanged();
    queueConfigWrite(QStringLiteral("trayCollapsed"), value);
}

void TopbarPanel::setTrayLayout(const QVariantList &orderList, int residentCount)
{
    QStringList order;
    order.reserve(orderList.size());
    for (const QVariant &entry : orderList) {
        const QString key = entry.toString().trimmed();
        if (!key.isEmpty() && !order.contains(key))
            order.append(key);
    }
    residentCount = order.isEmpty() ? 0 : qBound(0, residentCount, order.size());

    if (m_trayOrder == order && m_trayResidentCount == residentCount)
        return;
    m_trayOrder = order;
    m_trayResidentCount = residentCount;
    Q_EMIT trayLayoutChanged();
    queueConfigWrite(QStringLiteral("trayOrder"), m_trayOrder);
    queueConfigWrite(QStringLiteral("trayResidentCount"), m_trayResidentCount);
}

QString TopbarPanel::formatTime(const QTime &time) const
{
    if (m_clock24Hour)
        return time.toString(m_showSeconds ? QStringLiteral("HH:mm:ss") : QStringLiteral("HH:mm"));

    int hour = time.hour() % 12;
    if (hour == 0)
        hour = 12;
    QString text = QString::number(hour)
                 + QLatin1Char(':')
                 + QStringLiteral("%1").arg(time.minute(), 2, 10, QLatin1Char('0'));
    if (m_showSeconds)
        text += QLatin1Char(':') + QStringLiteral("%1").arg(time.second(), 2, 10, QLatin1Char('0'));
    text += time.hour() < 12 ? QStringLiteral(" AM") : QStringLiteral(" PM");
    return text;
}

void TopbarPanel::scheduleNextClockTick()
{
    const QTime now = QTime::currentTime();
    if (m_showSeconds) {
        m_clockTimer.start(qMax(20, 1000 - now.msec() + 2));
        return;
    }

    int delay = (60 - now.second()) * 1000 - now.msec() + 2;
    if (delay < 20)
        delay += 60 * 1000;
    m_clockTimer.start(delay);
}

void TopbarPanel::updateClock()
{
    const QDateTime now = QDateTime::currentDateTime();
    const QDate date = now.date();

    const QString time = formatTime(now.time());
    const QString weekday = LunarCalendar::weekdayName(date);
    QStringList dateParts;
    if (m_showDate) {
        dateParts << QStringLiteral("%1月%2日").arg(date.month()).arg(date.day());
    }
    if (m_showWeekday) {
        QString shortWeekday = weekday;
        shortWeekday.replace(QStringLiteral("星期"), QStringLiteral("周"));
        dateParts << shortWeekday;
    }
    const QString dateText = dateParts.join(QLatin1Char(' '));

    QString tooltip = QStringLiteral("%1年%2月%3日 %4")
                          .arg(date.year())
                          .arg(date.month())
                          .arg(date.day())
                          .arg(weekday);
    const QString lunar = LunarCalendar::fullLunar(date);
    if (!lunar.isEmpty())
        tooltip += QLatin1Char('\n') + lunar;
    const QString festival = LunarCalendar::festival(date);
    if (!festival.isEmpty())
        tooltip += QStringLiteral(" · ") + festival;

    const QString dateKey = date.toString(Qt::ISODate);
    const bool changed = time != m_timeText
                      || dateText != m_dateText
                      || weekday != m_weekdayText
                      || tooltip != m_tooltipText
                      || dateKey != m_todayDateKey
                      || date.year() != m_todayYear
                      || date.month() != m_todayMonth
                      || date.day() != m_todayDay;

    m_timeText = time;
    m_dateText = dateText;
    m_weekdayText = weekday;
    m_tooltipText = tooltip;
    m_todayDateKey = dateKey;
    m_todayYear = date.year();
    m_todayMonth = date.month();
    m_todayDay = date.day();

    if (changed)
        Q_EMIT clockChanged();
}

QString TopbarPanel::lunarText(int year, int month, int day) const
{
    return LunarCalendar::lunarText(QDate(year, month, day));
}

QString TopbarPanel::festival(int year, int month, int day) const
{
    return LunarCalendar::festival(QDate(year, month, day));
}

QString TopbarPanel::fullLunar(int year, int month, int day) const
{
    return LunarCalendar::fullLunar(QDate(year, month, day));
}

QString TopbarPanel::weekdayName(int year, int month, int day) const
{
    return LunarCalendar::weekdayName(QDate(year, month, day));
}

QVariantList TopbarPanel::calendarCells(int year, int month) const
{
    return LunarCalendar::monthCells(year, month, QDate::currentDate());
}

bool TopbarPanel::toggleLauncher()
{
    QString error;
    const bool ok = SystemActions::toggleLauncher(&error);
    if (!ok)
        qWarning() << "TopbarPanel: failed to toggle launcher:" << error;
    return ok;
}

bool TopbarPanel::performPowerAction(const QString &action)
{
    QString error;
    const bool ok = SystemActions::perform(action, &error);
    if (!ok)
        qWarning() << "TopbarPanel: power action failed:" << action << error;
    return ok;
}

void TopbarPanel::restoreDefaults()
{
    m_configSaveTimer.stop();
    m_pendingConfig.clear();

    m_loadingConfig = true;
    applyDefaults();
    m_loadingConfig = false;

    if (m_config && m_config->isValid()) {
        m_config->setValue(QStringLiteral("height"), m_panelHeight);
        m_config->setValue(QStringLiteral("color"), m_backgroundColor);
        m_config->setValue(QStringLiteral("opacity"), m_opacity);
        if (m_config->keyList().contains(QStringLiteral("syncDockAppearance")))
            m_config->setValue(QStringLiteral("syncDockAppearance"), m_syncDockAppearance);
        m_config->setValue(QStringLiteral("glassEffect"), m_glassEffect);
        m_config->setValue(QStringLiteral("fontSize"), m_fontSize);
        m_config->setValue(QStringLiteral("showDate"), m_showDate);
        m_config->setValue(QStringLiteral("showWeekday"), m_showWeekday);
        m_config->setValue(QStringLiteral("showSeconds"), m_showSeconds);
        m_config->setValue(QStringLiteral("clock24Hour"), m_clock24Hour);
        m_config->setValue(QStringLiteral("reserveSpace"), m_reserveSpace);
        m_config->setValue(QStringLiteral("autoHide"), m_autoHide);
        if (m_config->keyList().contains(QStringLiteral("autoCheckUpdates")))
            m_config->setValue(QStringLiteral("autoCheckUpdates"), m_autoCheckUpdates);
        m_config->setValue(QStringLiteral("trayCollapsed"), m_trayCollapsed);
        m_config->setValue(QStringLiteral("trayOrder"), m_trayOrder);
        m_config->setValue(QStringLiteral("trayResidentCount"), m_trayResidentCount);
    }

    updateClock();
}

D_APPLET_CLASS(TopbarPanel)

#include "topbarpanel.moc"
