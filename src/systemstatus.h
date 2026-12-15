// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#pragma once

#include <QObject>
#include <QString>
#include <QTimer>

class SystemStatus final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool networkAvailable READ networkAvailable NOTIFY networkChanged FINAL)
    Q_PROPERTY(bool networkOnline READ networkOnline NOTIFY networkChanged FINAL)
    Q_PROPERTY(QString networkStatus READ networkStatus NOTIFY networkChanged FINAL)
    Q_PROPERTY(QString networkName READ networkName NOTIFY networkChanged FINAL)
    Q_PROPERTY(QString networkType READ networkType NOTIFY networkChanged FINAL)

    Q_PROPERTY(bool bluetoothAvailable READ bluetoothAvailable NOTIFY bluetoothChanged FINAL)
    Q_PROPERTY(bool bluetoothEnabled READ bluetoothEnabled NOTIFY bluetoothChanged FINAL)
    Q_PROPERTY(QString bluetoothName READ bluetoothName NOTIFY bluetoothChanged FINAL)

    Q_PROPERTY(bool audioAvailable READ audioAvailable NOTIFY audioChanged FINAL)
    Q_PROPERTY(int volume READ volume NOTIFY audioChanged FINAL)
    Q_PROPERTY(bool muted READ muted NOTIFY audioChanged FINAL)
    Q_PROPERTY(QString audioSinkName READ audioSinkName NOTIFY audioChanged FINAL)

    Q_PROPERTY(bool batteryAvailable READ batteryAvailable NOTIFY batteryChanged FINAL)
    Q_PROPERTY(int batteryPercent READ batteryPercent NOTIFY batteryChanged FINAL)
    Q_PROPERTY(bool batteryCharging READ batteryCharging NOTIFY batteryChanged FINAL)
    Q_PROPERTY(bool batteryFull READ batteryFull NOTIFY batteryChanged FINAL)
    Q_PROPERTY(int batteryState READ batteryState NOTIFY batteryChanged FINAL)
    Q_PROPERTY(QString batteryDetail READ batteryDetail NOTIFY batteryChanged FINAL)

    Q_PROPERTY(int notificationCount READ notificationCount NOTIFY notificationChanged FINAL)
    Q_PROPERTY(bool notificationAvailable READ notificationAvailable NOTIFY notificationChanged FINAL)

public:
    explicit SystemStatus(QObject *parent = nullptr);

    void start();

    bool networkAvailable() const { return m_networkAvailable; }
    bool networkOnline() const { return m_networkOnline; }
    QString networkStatus() const { return m_networkStatus; }
    QString networkName() const { return m_networkName; }
    QString networkType() const { return m_networkType; }

    bool bluetoothAvailable() const { return m_bluetoothAvailable; }
    bool bluetoothEnabled() const { return m_bluetoothEnabled; }
    QString bluetoothName() const { return m_bluetoothName; }

    bool audioAvailable() const { return m_audioAvailable; }
    int volume() const { return m_volume; }
    bool muted() const { return m_muted; }
    QString audioSinkName() const { return m_audioSinkName; }

    bool batteryAvailable() const { return m_batteryAvailable; }
    int batteryPercent() const { return m_batteryPercent; }
    bool batteryCharging() const { return m_batteryCharging; }
    bool batteryFull() const { return m_batteryFull; }
    int batteryState() const { return m_batteryState; }
    QString batteryDetail() const { return m_batteryDetail; }

    int notificationCount() const { return m_notificationCount; }
    bool notificationAvailable() const { return m_notificationAvailable; }

    Q_INVOKABLE void refresh();

    Q_INVOKABLE void setVolume(int percent);
    Q_INVOKABLE void adjustVolume(int delta);
    Q_INVOKABLE void toggleMute();
    Q_INVOKABLE void toggleBluetooth();

    Q_INVOKABLE void openNetworkSettings();
    Q_INVOKABLE void openBluetoothSettings();
    Q_INVOKABLE void openSearch();
    Q_INVOKABLE void toggleNotificationCenter();
    Q_INVOKABLE void toggleControlCenter();
    Q_INVOKABLE void openControlCenterModule(const QString &module);

Q_SIGNALS:
    void networkChanged();
    void bluetoothChanged();
    void audioChanged();
    void batteryChanged();
    void notificationChanged();

private Q_SLOTS:
    void flushVolume();

private:
    void refreshNetwork();
    void refreshBluetooth();
    void refreshAudio();
    void refreshBattery();
    void refreshNotifications();

    void setNetworkState(bool available, bool online, const QString &status,
                         const QString &name, const QString &type);
    void setBluetoothState(bool available, bool enabled, const QString &name);
    void setAudioState(bool available, int volume, bool muted, const QString &sinkName);
    void setBatteryState(bool available, int percent, bool charging, bool full,
                         int state, const QString &detail);
    void setNotificationState(bool available, int count);
    static QString normalizeNetworkType(const QString &type);
    static QString formatDuration(qlonglong seconds);
    static bool callAndLog(const QString &service, const QString &path, const QString &interface,
                           const QString &method, const QVariantList &arguments = {});

    QTimer m_pollTimer;
    QTimer m_volumeTimer;

    bool m_started = false;
    bool m_networkPending = false;
    bool m_bluetoothPending = false;
    bool m_audioPending = false;
    bool m_batteryPending = false;
    bool m_notificationPending = false;

    bool m_networkAvailable = false;
    bool m_networkOnline = false;
    QString m_networkStatus = QStringLiteral("unavailable");
    QString m_networkName;
    QString m_networkType;

    bool m_bluetoothAvailable = false;
    bool m_bluetoothEnabled = false;
    QString m_bluetoothName;
    QString m_adapterPath;

    bool m_audioAvailable = false;
    int m_volume = 0;
    bool m_muted = false;
    QString m_audioSinkName;
    QString m_defaultSinkPath;
    int m_pendingVolume = -1;

    bool m_batteryAvailable = false;
    int m_batteryPercent = 0;
    bool m_batteryCharging = false;
    bool m_batteryFull = false;
    int m_batteryState = 0;
    QString m_batteryDetail;

    bool m_notificationAvailable = false;
    int m_notificationCount = 0;
};
