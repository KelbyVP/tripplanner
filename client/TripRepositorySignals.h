#pragma once

#include <QObject>
#include <QString>

/// QObject sibling of ITripRepository. A fake stays a plain type.
class TripRepositorySignals : public QObject
{
    Q_OBJECT

public:
    explicit TripRepositorySignals(QObject *parent = nullptr)
        : QObject(parent)
    {
    }

signals:
    void changed();
    void writeSettled(QString writeId);
    void writeConflicted(QString writeId, QString collection, QString uuid,
                         QString field);
    void writeRefused(QString itemId, int status);
};
