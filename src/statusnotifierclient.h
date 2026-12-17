// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#pragma once

#include <QDBusArgument>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

class StatusNotifierClient final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList trayItems READ trayItems NOTIFY trayItemsChanged FINAL)
    Q_PROPERTY(QVariantMap inputMethod READ inputMethod NOTIFY inputMethodChanged FINAL)
    Q_PROPERTY(bool available READ available NOTIFY availableChanged FINAL)

public:
    explicit StatusNotifierClient(QObject *parent = nullptr);

    void start();

    QVariantList trayItems() const { return m_trayItems; }
    QVariantMap inputMethod() const { return m_inputMethod; }
    bool available() const { return m_available; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void activateItem(const QString &service, const QString &path, int x, int y);
    Q_INVOKABLE void contextMenu(const QString &service, const QString &path, int x, int y);
    Q_INVOKABLE void secondaryActivate(const QString &service, const QString &path, int x, int y);
    Q_INVOKABLE void scrollItem(const QString &service, const QString &path, int delta,
                               const QString &orientation = QStringLiteral("Vertical"));
    Q_INVOKABLE QVariantList fetchMenu(const QString &service, const QString &path, int parentId = 0);
    Q_INVOKABLE void triggerMenuItem(const QString &service, const QString &path, int itemId);

Q_SIGNALS:
    void trayItemsChanged();
    void inputMethodChanged();
    void availableChanged();

private Q_SLOTS:
    void onItemRegistered(const QString &serviceOrPath);
    void onItemUnregistered(const QString &serviceOrPath);
    void onItemChanged();
    void onItemStatusChanged(const QString &status);

private:
    struct ItemInfo {
        QString key;
        QString service;
        QString path;
        QString id;
        QString title;
        QString iconName;
        QString iconThemePath;
        QString iconData;
        QString label;
        QString status;
        QString menuPath;
        bool itemIsMenu = false;
        bool isInputMethod = false;
        int iconRetryCount = 0;
    };

    struct MenuNode {
        int id = 0;
        QVariantMap properties;
        QVector<MenuNode> children;
    };

    void refreshList();
    void requestItem(const ItemInfo &item);
    void scheduleIconRetry(const QString &key);
    void setAvailable(bool available);
    void rebuildModels();
    QVariantMap itemToVariant(const ItemInfo &item) const;
    QString iconForItem(const ItemInfo &item, const QVariantMap &properties);
    static QString normalizedItemKey(const QString &entry, QString *service, QString *path);
    static QString friendlyTitle(const QString &id, const QString &title);
    static bool looksLikeInputMethod(const QString &id, const QString &title,
                                     const QString &iconName);
    static QString deriveInputLabel(const ItemInfo &item);
    static void readMenuNode(const QDBusArgument &argument, MenuNode *node);
    bool isKnownItem(const QString &service, const QString &path) const;
    bool isKnownMenu(const QString &service, const QString &menuPath) const;

    QHash<QString, ItemInfo> m_items;
    QStringList m_order;
    QSet<QString> m_inflightItems;
    QHash<QString, QString> m_iconCache;
    QVariantList m_trayItems;
    QVariantMap m_inputMethod;
    bool m_available = false;
    bool m_started = false;
    bool m_listPending = false;
    QTimer m_refreshTimer;
    QTimer m_pollTimer;
    QTimer m_iconRetryTimer;
};
