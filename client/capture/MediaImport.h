#pragma once

#include "capture/CaptureClock.h"
#include "capture/CaptureIndex.h"
#include "capture/ClockSource.h"
#include "capture/StorageSource.h"
#include "platform/IPlatformServices.h"

#include <QByteArray>
#include <QString>
#include <QVector>

#include <functional>

/// One picked file, bytes already read. The URL/item id never leave the picker.
struct PickedPhoto {
    QByteArray bytes;
    QString filename;
    QString mime;
    QString kind;
};

class PhotoPicker
{
public:
    virtual ~PhotoPicker() = default;
    virtual QVector<PickedPhoto> pick() = 0;
    void setDeliver(std::function<void(QVector<PickedPhoto>)> fn)
    {
        m_deliver = std::move(fn);
    }

protected:
    std::function<void(QVector<PickedPhoto>)> m_deliver;
};

struct ImportResult {
    int added{0};
    int duplicates{0};
    int trashDuplicates{0};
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
    void setFileByPhotoDate(bool on);
    void setImportRoute(const QString &route);
    ImportResult ingest(const QVector<PickedPhoto> &photos);

private:
    CaptureIndex *m_index{nullptr};
    StorageSource *m_storage{nullptr};
    ClockSource *m_clock{nullptr};
    IPlatformServices *m_platform{nullptr};
    QString m_mediaRoot;
    DayStamp m_stamp;
    bool m_fileByPhotoDate{false};
    QString m_importRoute{QStringLiteral("picker")};
};
