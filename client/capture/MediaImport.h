#pragma once

#include "capture/CaptureClock.h"
#include "capture/CaptureIndex.h"
#include "capture/CaptureSources.h"
#include "platform/IPlatformServices.h"

#include <QByteArray>
#include <QString>
#include <QVector>

/// One picked file, bytes already read. The URL/item id never leave the picker.
struct PickedPhoto {
    QByteArray bytes;
    QString filename;
    QString mime;
};

class PhotoPicker
{
public:
    virtual ~PhotoPicker() = default;
    virtual QVector<PickedPhoto> pick() = 0;
};

struct ImportResult {
    int added{0};
    int duplicates{0};
    bool storageFull{false};
};

/// Copy-whole ingest. One CaptureIndex. source is a field, never a class filter.
class MediaImport
{
public:
    void setIndex(CaptureIndex *index);
    void setStorage(StorageSource *storage);
    void setClock(ClockSource *clock);
    void setPlatform(IPlatformServices *platform);
    void setMediaRoot(const QString &root);
    void setDayStamp(const DayStamp &stamp);
    ImportResult ingest(const QVector<PickedPhoto> &photos);

private:
    CaptureIndex *m_index{nullptr};
    StorageSource *m_storage{nullptr};
    ClockSource *m_clock{nullptr};
    IPlatformServices *m_platform{nullptr};
    QString m_mediaRoot;
    DayStamp m_stamp;
};
