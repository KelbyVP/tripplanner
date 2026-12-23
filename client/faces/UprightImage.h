#pragma once

#include <QBuffer>
#include <QByteArray>
#include <QImage>
#include <QImageReader>

/// Decodes image bytes honoring EXIF orientation tags so portrait phone JPEGs
/// arrive upright before detection, cropping, or tensor conversion.
inline QImage decodeUprightImage(const QByteArray &bytes)
{
    if (bytes.isEmpty())
        return {};
    QBuffer buffer;
    buffer.setData(bytes);
    if (!buffer.open(QIODevice::ReadOnly))
        return {};
    QImageReader reader(&buffer);
    reader.setAutoTransform(true);
    return reader.read();
}
