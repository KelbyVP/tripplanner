#include "screening/MetadataScreenRule.h"

#include "PackReader.h"
#include "media/MediaInstant.h"

#include <QBuffer>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QPair>
#include <QSize>
#include <QVector>

#include <algorithm>

// Qt's Q_INIT_RESOURCE declares inside the calling namespace; these callers sit in an anonymous one.
int qInitResources_screenpanels();

namespace {

/// The 16 device panels live in kit/data/screen_panels. A screenshot is
/// exactly panel-sized; a photograph off the same phone is not, so the pack
/// discriminates without a model. A missing pack matches nothing.
const QVector<QPair<int, int>> &deviceScreens()
{
    static const QVector<QPair<int, int>> screens = [] {
        ::qInitResources_screenpanels();
        const PackRead read = PackReader::shipped(QStringLiteral(
            ":/qt/qml/TripPlanner/kit/data/screen_panels/packs/2026.09.1.json"));
        QVector<QPair<int, int>> out;
        if (!read.ok())
            return out;
        const QJsonArray panels = read.document.object().value(QStringLiteral("panels")).toArray();
        for (const QJsonValue &row : panels) {
            const QJsonObject panel = row.toObject();
            out.append(qMakePair(panel.value(QStringLiteral("short_px")).toInt(),
                                 panel.value(QStringLiteral("long_px")).toInt()));
        }
        return out;
    }();
    return screens;
}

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
    for (const auto &screen : deviceScreens()) {
        if (shortSide == screen.first && longSide == screen.second)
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
