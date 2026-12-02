#pragma once

#include <QObject>
#include <QString>

class QAbstractItemModel;
class CaptureIndex;

class MemoriesViewModel;

class MemoriesListVM : public QObject
{
    Q_OBJECT
public:
    explicit MemoriesListVM(MemoriesViewModel &owner) : QObject(nullptr), m_owner(owner) {}
    void setIndex(CaptureIndex *index);
    QAbstractItemModel *items() const;
    QAbstractItemModel *trashItems() const;
    bool hasItems() const;
    int count() const;
    int trashCount() const;
    // MemoriesListVM 6
    QString emptyLine() const;
    QString filterEmptyLine() const;
    QString trashLabel() const;
    void setKindFilter(const QString &kind);
    void refresh();
    QString dayHeading(const QString &isoDay) const;
    // MemoriesListVM 12
    void openDay(const QString &dayDate);
    void rebuild();

private:
    MemoriesViewModel &m_owner;
};
