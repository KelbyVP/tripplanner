#pragma once

#include "TripData.h"

#include <QString>
#include <QVector>

class QJsonArray;

/// Brief 11 seam 1. Pure: no transport, no file, no device clock, no Qt UI type.
/// One server occasion row in, one painted diary row out.
///
/// Two rules this namespace exists to keep honest:
///   K10  no display field is a constant. `critical` is derived from the row's
///        own kind AND the day's all-aboard time; `eyebrow` and `detail` are
///        copied from the curator's columns and are empty when she left them so.
///   K12  `time` is formatted from `start`, and the RAW `start` stays on the row
///        because the artwork subject key is built from it, not from "7:30 AM".
namespace OccasionMapper {

/// One occasion as the server holds it, plus the one day-level value the K10
/// critical rule needs. Field names are the client's; `dressCode` is the row's
/// `dress_code` and lands on `Occasion::note`.
struct OccasionDraft {
    QString id;
    QString dayId;
    QString kind;
    QString label;
    QString start;     // raw HH:MM, exactly as the row holds it
    QString end;
    QString dressCode;
    QString eyebrow;   // K9 column, curator-owned
    QString detail;    // K9 column, curator-owned
    QString allAboard; // the day's all-aboard time, for the K10 critical rule
};

/// Minutes since midnight, or -1. Accepts only zero-padded HH:MM with hour
/// 00-23 and minute 00-59, the same rule as timeline_lib.parseShipTime, so an
/// unpadded "9:00" is rejected here exactly as Brief 05 K12 rejects it there.
int shipTimeMinutes(const QString &hhmm);

/// The fixture-shaped display time: "07:30" reads as "7:30 AM", "18:30" as
/// "6:30 PM", "00:00" as "12:00 AM", "12:00" as "12:00 PM". A start this
/// namespace cannot parse yields an empty string; the caller keeps the raw one.
QString formatShipTime(const QString &hhmm);

/// Sorted (Brief 05 K13, K11) and mapped (K10, K12). Order is start ascending,
/// rows with no usable start last, then label, then id - a total order, so two
/// rows never tie.
QVector<Occasion> mapOccasions(QVector<OccasionDraft> drafts);

/// The same, from a list reply's `items`. A non-object item is skipped. When
/// `visibleDayId` is non-empty it wins over each item's own `day`, so a row can
/// never be painted under a day the caller did not ask for.
///
/// `allAboard` is the day's `days.all_aboard`, stamped on every draft, and it
/// carries NO default on purpose: it is the whole K10 discriminator, and a
/// defaulted argument would let a future call site drop it silently and
/// reproduce the two-red-rows defect with nothing failing to say so.
QVector<Occasion> mapOccasionItems(const QJsonArray &items, const QString &visibleDayId,
                                   const QString &allAboard);

} // namespace OccasionMapper
