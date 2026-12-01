#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QString>

/// The create requests ArtworkCache could not send. A separate file from the
/// byte cache, so a pending list and a plate never share a writer.
class ArtworkPendingQueue
{
public:
    explicit ArtworkPendingQueue(QString root);

    void enqueue(const QJsonObject &request);
    QJsonArray requests() const;
    void save(const QJsonArray &requests);

private:
    QString m_root;
};
