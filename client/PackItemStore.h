#pragma once

#include "store/ScopedCatalogStore.h"

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QVector>

struct CustomPackItem {
    QString id;
    QString tripId;
    QString name;
    QString category{QStringLiteral("essential")};
    bool packed{false};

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
    void removeItem(const QString &id);
    void clear();

signals:
    void itemsChanged();

private:
    void load();
    QString defaultStoragePath() const;

    QVector<CustomPackItem> m_items;
    QString m_storagePath;
    QString m_scopeId{QStringLiteral("default")};
    mutable ScopedCatalogStore m_backend;
};
