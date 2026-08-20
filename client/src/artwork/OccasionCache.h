#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QString>

class OccasionCache
{
public:
    explicit OccasionCache(const QString &directory);
    bool write(const QJsonObject &root);
    bool read(QJsonObject *out) const;
    void upsertDay(const QString &isoDate,
                   const QString &dayId,
                   const QJsonArray &items);
    QJsonArray itemsFor(const QString &isoDate) const;
    QString dayIdFor(const QString &isoDate) const;

private:
    QString m_path;
};
