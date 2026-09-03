#include "screening/MetadataScreenRule.h"

#include "capture/MediaInstant.h"

#include <QBuffer>
#include <QImageReader>
#include <QSize>

#include <algorithm>

namespace {

/// Panels the four travelers' devices and the machines they grab from actually
/// have, short side first. A screenshot is exactly panel-sized; a photograph
/// off the same phone is not (4032x3024 on an iPhone, and every Android sensor
/// is wider still), so the table discriminates without a model.
constexpr int kDeviceScreens[][2] = {
    {750, 1334},  // iPhone 6, 7, 8, SE 2/3
    {828, 1792},  // iPhone XR, 11
    {1080, 1920}, // Android FHD, and a 1080p desktop grab
    {1080, 2400}, // the common Android 20:9 panel
    {1125, 2436}, // iPhone X, XS, 11 Pro
    {1170, 2532}, // iPhone 12, 13, 14, 16e
    {1179, 2556}, // iPhone 15, 16
    {1242, 2688}, // iPhone XS Max, 11 Pro Max
    {1284, 2778}, // iPhone 12, 13, 14 Pro Max
    {1290, 2796}, // iPhone 15, 16 Pro Max
    {1440, 2560}, // Android QHD
    {1440, 3120}, // Pixel Pro
    {1620, 2160}, // iPad 10.2
    {1668, 2388}, // iPad Pro 11, iPad Air
    {2048, 2732}, // iPad Pro 12.9
    {2160, 3840}, // a 4K desktop grab
};

/// The Brief 15 source token MediaImport stamps on anything that came in from
/// the picker (MediaImport.cpp: row.source = "imported"). Capture writes
/// "app_capture" instead, and this app never writes PNG.
const QLatin1String kImportedSource("imported");

bool isPngMime(const QString &mime)
{
    return mime.trimmed().compare(QLatin1String("image/png"), Qt::CaseInsensitive) == 0;
}

} // namespace

bool screenMatchesKnownDeviceScreen(int widthPx, int heightPx)
{
    if (widthPx <= 0 || heightPx <= 0)
        return false;
    const int shortSide = std::min(widthPx, heightPx);
    const int longSide = std::max(widthPx, heightPx);
    for (const auto &screen : kDeviceScreens) {
        if (shortSide == screen[0] && longSide == screen[1])
            return true;
    }
    return false;
}

bool screenIsScreenshot(const ScreenMetadata &meta)
{
    // A screenshot has no camera behind it, and that half is checked first
    // because a phone photograph is routinely screen-shaped. With the stamp
    // present no other signal can fire the rule, so a real photograph is out
    // however it is shaped and whatever it was imported as.
    if (!meta.make.trimmed().isEmpty() || !meta.model.trimmed().isEmpty())
        return false;
    // Past that, either discriminator is enough on its own: the file is the
    // size of a panel, or it is a PNG that arrived from the camera roll - a
    // format no camera in this trip writes.
    if (screenMatchesKnownDeviceScreen(meta.widthPx, meta.heightPx))
        return true;
    return isPngMime(meta.mime) && meta.source.trimmed() == kImportedSource;
}

ScreenMetadata screenMetadataFrom(const QString &mime,
                                  const QString &source,
                                  const QByteArray &bytes)
{
    ScreenMetadata meta;
    meta.mime = mime;
    meta.source = source;
    const JpegExif exif = parseJpegExif(bytes);
    meta.make = exif.make;
    meta.model = exif.model;
    // Header only. Screening runs over a whole day's promotion set, and the
    // dimensions are in the first few bytes of every format here, so nothing
    // is decoded to ask one question about shape.
    QBuffer buffer;
    buffer.setData(bytes);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    const QSize size = reader.size();
    if (size.isValid()) {
        meta.widthPx = size.width();
        meta.heightPx = size.height();
    }
    return meta;
}
