#pragma once

#include <QByteArray>
#include <QString>

/// Brief 19 K6, Tier 0. Everything the screenshot rule is allowed to look at.
/// The rule is handed this and nothing else - no path, no file handle, no
/// pixels - the same discipline ScreeningService keeps with its bytes.
struct ScreenMetadata {
    /// EXIF IFD0 Make (0x010F) and Model (0x0110), as the one EXIF reader
    /// returns them. A camera stamps both; nothing that draws a screen does.
    QString make;
    QString model;
    /// The Brief 15 index.json mime and source of this row.
    QString mime;
    QString source;
    /// Stored pixel dimensions, 0 when nobody could read a header.
    int widthPx{0};
    int heightPx{0};
};

/// True when the dimensions are those of a device screen, in either
/// orientation. A grab is exactly as wide as the panel it came from, which is
/// the one measurement a photograph almost never matches.
bool screenMatchesKnownDeviceScreen(int widthPx, int heightPx);

/// Brief 19 K6. Screenshot from metadata alone, no model required. A camera
/// stamp is disqualifying on its own; past that, either a screen-shaped file
/// or a PNG off the camera roll is enough.
bool screenIsScreenshot(const ScreenMetadata &meta);

/// Bytes in, metadata out. The one place screening reads EXIF and the one
/// place it reads a size, so neither gets a second implementation: the EXIF
/// half is capture/MediaInstant.h's parseJpegExif, the reader the 36b0bb76
/// stack unified, and the size half reads the header without decoding pixels.
ScreenMetadata screenMetadataFrom(const QString &mime,
                                  const QString &source,
                                  const QByteArray &bytes);
