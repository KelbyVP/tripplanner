#pragma once

#include "DayEventStore.h"

#include <QDate>
#include <QObject>
#include <QString>
#include <QVector>

/// Diary paint over the injected DayEventStore. Today asks this for the
/// merged occasion rows instead of reading the store itself.
class DiaryVM : public QObject
{
    Q_OBJECT

public:
    explicit DiaryVM(QObject *parent = nullptr);

    void setStore(DayEventStore *store);
    DayEventStore *store() const { return m_store; }

    /// Repository rows plus traveler events for the date, sorted when the
    /// store has anything to add. No store leaves the repository rows as they
    /// arrived.
    QVector<Occasion> paint(const QVector<Occasion> &repoRows, const QDate &date) const;

    void save(const DayEventEntry &event);
    void remove(const QString &id);

signals:
    void eventsChanged();

private:
    DayEventStore *m_store{nullptr};
};
