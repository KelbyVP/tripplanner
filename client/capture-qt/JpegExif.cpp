#include "capture-qt/JpegExif.h"

#include <QBuffer>
#include <QImageWriter>
#include <QIODevice>

QByteArray appendExifOrientation(const QByteArray &jpeg)
{
    if (jpeg.size() < 2 || quint8(jpeg.at(0)) != 0xFF || quint8(jpeg.at(1)) != 0xD8)
        return jpeg;

    constexpr quint16 kExifOrientationTag = 0x0112;
    QByteArray tiff;
    tiff.append("II");
    tiff.append(char(0x2a));
    tiff.append(char(0x00));
    tiff.append(char(0x08));
    tiff.append(char(0x00));
    tiff.append(char(0x00));
    tiff.append(char(0x00));
    tiff.append(char(0x01));
    tiff.append(char(0x00));
    tiff.append(char(kExifOrientationTag & 0xFF));
    tiff.append(char((kExifOrientationTag >> 8) & 0xFF));
    tiff.append(char(0x03));
    tiff.append(char(0x00));
    tiff.append(char(0x01));
    tiff.append(char(0x00));
    tiff.append(char(0x00));
    tiff.append(char(0x00));
    tiff.append(char(0x01));
    tiff.append(char(0x00));
    tiff.append(char(0x00));
    tiff.append(char(0x00));
    tiff.append(char(0x00));
    tiff.append(char(0x00));
    tiff.append(char(0x00));
    tiff.append(char(0x00));

    QByteArray payload;
    payload.append("Exif");
    payload.append(char(0));
    payload.append(char(0));
    payload.append(tiff);

    QByteArray app1;
    app1.append(char(0xFF));
    app1.append(char(0xE1));
    const int len = payload.size() + 2;
    app1.append(char((len >> 8) & 0xFF));
    app1.append(char(len & 0xFF));
    app1.append(payload);

    QByteArray out;
    out.append(char(0xFF));
    out.append(char(0xD8));
    out.append(app1);
    out.append(jpeg.constData() + 2, jpeg.size() - 2);
    return out;
}

QByteArray encodeJpeg92(const QImage &image)
{
    if (image.isNull())
        return {};
    // Android stills often arrive as YUV / RGBA8888; QImageWriter("jpeg")
    // rejects those and returned {} — harvestStill then finished an empty
    // take and the session toasted "Need the camera" with the camera open.
    const QImage rgb = (image.format() == QImage::Format_RGB32)
        ? image
        : image.convertToFormat(QImage::Format_RGB32);
    if (rgb.isNull())
        return {};
    QByteArray jpeg;
    QBuffer buf(&jpeg);
    if (!buf.open(QIODevice::WriteOnly))
        return {};
    QImageWriter writer(&buf, "jpeg");
    writer.setQuality(92);
    if (!writer.write(rgb))
        return {};
    buf.close();
    return appendExifOrientation(jpeg);
}
