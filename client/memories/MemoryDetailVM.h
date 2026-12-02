#pragma once

#include <QObject>
#include <QString>
#include "media/CaptureRecord.h"

class LocationSource;

class MemoriesViewModel;

class MemoryDetailVM : public QObject
{
    Q_OBJECT
public:
    explicit MemoryDetailVM(MemoriesViewModel &owner) : QObject(nullptr), m_owner(owner) {}
    bool selectNeighbor(int delta);
    QString neighborSource(int delta) const;
    void setLocation(LocationSource *location);
    void select(const QString &id);
    void clearSelection();
    bool setSelectedCaption(const QString &text);
    // MemoryDetailVM 6
    void paintSelection(const CaptureRecord &row);
    QString whereLine(const CaptureRecord &rec) const;

private:
    MemoriesViewModel &m_owner;
};
