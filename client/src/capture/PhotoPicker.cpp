#include "PhotoPicker.h"

#include <QMetaType>

PhotoPicker::PhotoPicker(QObject *parent)
    : QObject(parent)
{
    // Queued emit from an activity-result thread needs the payload type.
    qRegisterMetaType<PickedMedia>("PickedMedia");
    qRegisterMetaType<QVector<PickedMedia>>("QVector<PickedMedia>");
}

PhotoPicker::~PhotoPicker() = default;
