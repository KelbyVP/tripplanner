#pragma once

#include <QByteArray>
#include <QMetaType>
#include <QObject>
#include <QString>
#include <QVector>

/// Bytes already read from the picker. Never a URL or a picked item id.
struct PickedMedia {
    QByteArray bytes;
    QString filename;
    QString mime;
};

/// Async system or folder picker. requestPick never blocks the caller.
class PhotoPicker : public QObject
{
    Q_OBJECT

public:
    explicit PhotoPicker(QObject *parent = nullptr);
    ~PhotoPicker() override;

    virtual void requestPick() = 0;

signals:
    void picked(const QVector<PickedMedia> &items);
    void pickCancelled();
};

Q_DECLARE_METATYPE(PickedMedia)
Q_DECLARE_METATYPE(QVector<PickedMedia>)
