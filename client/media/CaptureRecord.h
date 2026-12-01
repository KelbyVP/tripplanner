#pragma once

#include "media/ScreenVerdict.h"

#include <QString>

#include <optional>

/// Brief 15 index.json entries[] row. Every schema key is a named field so a
/// round trip cannot drop an empty. No server_id: K33 keeps one remote key.

struct CaptureCoords {
    double lat{0};
    double lon{0};
};

struct CaptureRecord {
    QString id;
    QString kind;
    QString source;
    QString importFilename;
    QString importCapturedAt;
    QString importDevice;
    QString path;
    QString poster;
    int durationMs{0};
    QString sha256;
    qint64 bytes{0};
    QString mime;
    QString wallAt;
    QString shipAt;
    QString portAt;
    QString dayDate;
    QString dayId;
    QString occasionId;
    std::optional<CaptureCoords> coords;
    double fixAccuracyM{0};
    QString placeName;
    /// Pixels already match how the phone was held. Missing on older rows,
    /// which is what the landscape repair looks for.
    bool pixelsUpright{false};
    /// This build encoded the hold, or the repair has already decided.
    /// Tall buffers are not turned: a portrait hold is already upright.
    bool holdBaked{false};
    /// The capture-time display orientation (the display hold) for NEW takes
    /// only. A take captured this build records how the phone was held;
    /// historical tall files carry no such signal (absent -> 0) and are not
    /// turned. This is the persisted discriminator between a portrait-shaped
    /// sideways landscape and an upright portrait for future consumers.
    int holdDegrees{0};
    std::optional<int> shipOffsetMin;
    double clockConfidence{0};
    QString offsetSource;
    QString deviceLocalId;
    QString scopeKind;
    QString scopeId;
    QString caption;
    QString transcript;
    bool screened{false};
    QString screenState;
    /// Brief 19 K10. The screening verdict, on this device only: it is never
    /// written to the wire and it is dropped on ingest. Absent means nobody has
    /// screened this item, which is not the same as clean.
    std::optional<ScreenVerdict> screen;
    QString importRoute;
    QString reviewState;
    QString trashAfter;
    QString backup;
    QString createdBy;
    QString remoteId;
};
