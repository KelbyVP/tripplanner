#pragma once

#include "store/ScopedCatalogStore.h"

#include <QJsonObject>
#include <QObject>
#include <QSet>
#include <QString>
#include <QVector>

struct CustomPackItem {
    QString id;
    QString tripId;
    QString name;
    QString category{QStringLiteral("essential")};
    bool packed{false};
    bool locked{false};
    bool generated{false};
    double weightKg{0.0};
    QString reason;
    int coverCount{1};

    QJsonObject toJson() const;
    static CustomPackItem fromJson(const QJsonObject &obj);
};

class PackItemStore : public QObject
{
    Q_OBJECT

public:
    explicit PackItemStore(QObject *parent = nullptr);
    static PackItemStore *defaultStore();

    void setStoragePath(const QString &path);
    QString storagePath() const;
    QString databasePath() const;

    void setScopeId(const QString &scopeId);
    QString scopeId() const { return m_scopeId; }

    QVector<CustomPackItem> items() const { return m_items; }
    QVector<CustomPackItem> forTrip(const QString &tripId) const;
    bool contains(const QString &id) const;

    void saveItem(const CustomPackItem &item);
    bool setPacked(const QString &id, bool packed);
    bool setLocked(const QString &id, bool locked);
    bool isLocked(const QString &id) const;
    void removeUnlockedGeneratedForTrip(const QString &tripId);
    void removeItem(const QString &id);
    void clear();

signals:
    void itemsChanged();

private:
    void load();
    QString defaultStoragePath() const;
    static QString lockRecordId(const QString &itemId);

    QVector<CustomPackItem> m_items;
    QSet<QString> m_externalLocks;
    QString m_storagePath;
    QString m_scopeId{QStringLiteral("default")};
    mutable ScopedCatalogStore m_backend;
};
