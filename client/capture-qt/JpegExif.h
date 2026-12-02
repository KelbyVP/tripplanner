#pragma once

#include <QByteArray>
#include <QImage>

/// Byte-level EXIF Orientation writer and the JPEG 92 encoder the still
/// path uses. The reader of the same tags lives on MediaInstant.
QByteArray appendExifOrientation(const QByteArray &jpeg);
QByteArray encodeJpeg92(const QImage &image);
