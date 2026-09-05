#pragma once

// K-12. The day-identity refresh lists the trip's `segments` after its `days`,
// because the journal's vehicle name is a per-day answer resolved from those
// rows (021 G.5 moved it off `trips.ship`). A fake transport that answers only
// the day list therefore leaves the refresh at "offline" forever.
//
// Shared harness rather than a helper per suite: eight suites need the same
// three lines, and a copy of them per suite is exactly the second author that
// would let one of them drift to a path the descriptor no longer requests.

#include "FakeArtworkTransport.h"

#include <QByteArray>
#include <QString>

namespace TpSegmentScript {

/// The one endpoint `kDayIdentityDescriptor` lists segments from.
inline const QString &path()
{
    static const QString p = QStringLiteral("/api/collections/segments/records");
    return p;
}

/// A single page carrying the given raw item objects.
inline QByteArray listBody(const QByteArray &itemsJson)
{
    return QByteArrayLiteral("{\"page\":1,\"perPage\":50,\"totalPages\":1,\"items\":[")
           + itemsJson + QByteArrayLiteral("]}");
}

/// The default for a suite that does not care which vehicle a day names: the
/// trip lists no legs, so every day names none. It is an answered empty list,
/// never a missing script - the difference is the whole of K-12's fail-closed
/// half, and a suite that wants the failure scripts the failure itself.
inline void scriptNone(FakeArtworkTransport &fake)
{
    ArtworkReply reply;
    reply.status = 200;
    reply.body = listBody(QByteArray());
    fake.script(QStringLiteral("GET"), path(), reply);
}

/// The legs a suite does care about, as raw `segments` item JSON.
inline void scriptItems(FakeArtworkTransport &fake, const QByteArray &itemsJson)
{
    ArtworkReply reply;
    reply.status = 200;
    reply.body = listBody(itemsJson);
    fake.script(QStringLiteral("GET"), path(), reply);
}

/// The Escape's one sailing leg, spanning the whole trip. The vehicle name the
/// journal painted from `trips.ship` before 021 moved it here.
inline QByteArray escapeSailItem()
{
    return QByteArrayLiteral(
        "{\"id\":\"seg-sail\",\"kind\":\"sail\",\"start\":\"2026-09-26 00:00:00.000Z\","
        "\"end\":\"2026-10-12 00:00:00.000Z\",\"vehicle_name\":\"Norwegian Escape\"}");
}

inline void scriptEscapeSail(FakeArtworkTransport &fake)
{
    scriptItems(fake, escapeSailItem());
}

} // namespace TpSegmentScript
