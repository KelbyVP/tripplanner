#pragma once

#include "ReplyJson.h"

#include <QJsonArray>
#include <QString>

namespace tpchannel {

inline const QString kIdle = QStringLiteral("idle");
inline const QString kChecking = QStringLiteral("checking");
inline const QString kFailed = QStringLiteral("failed");
inline const QString kOffline = QStringLiteral("offline");
inline const QString kPostcard = QStringLiteral("postcard");
inline const QString kRequesting = QStringLiteral("requesting");
inline const QString kReady = QStringLiteral("ready");
inline const QString kEmpty = QStringLiteral("empty");
inline const QString kNone = QStringLiteral("none");
inline const QString kLastGood = QStringLiteral("lastGood");
inline const QString kLive = QStringLiteral("live");
inline const QString kLogLive = QStringLiteral("live");
inline const QString kLogCache = QStringLiteral("cache");
inline const QString kLogIdle = QStringLiteral("idle");
inline const QString kUnknown = QStringLiteral("unknown");
inline const QString kAllowed = QStringLiteral("allowed");
inline const QString kDenied = QStringLiteral("denied");
inline const QString kShareOff = QStringLiteral("off");
inline const QString kShareNoDay = QStringLiteral("no-day");
inline const QString kShareQueued = QStringLiteral("queued");
inline const QString kShareRefused = QStringLiteral("refused");
inline const QString kShareSent = QStringLiteral("sent");

/// One page of a records-API list response, or nothing.
///
/// The identity walks used to read `body.value("items").toArray()` and
/// `body.value("totalPages").toInt()` straight, and both of those coercions
/// answer for a body that carries no such key: an empty array, and zero. So a
/// 200 that is not a list page at all read as a page with no rows and no page
/// after it. A missing page then wrote a short calendar over a good last-good
/// file. A page must carry an `items` array and a numeric `totalPages`. An
/// answered empty page is a hit.
inline bool listPageOf(const ArtworkReply &reply, QJsonArray *items, int *totalPages)
{
    const QJsonObject body = objectOf(reply);
    const QJsonValue rows = body.value(QStringLiteral("items"));
    const QJsonValue pages = body.value(QStringLiteral("totalPages"));
    if (!rows.isArray() || !pages.isDouble())
        return false;
    *items = rows.toArray();
    *totalPages = pages.toInt();
    return true;
}

/// "Halifax, Canada" splits on the last comma. A title with no comma is the
/// port and an empty country. Both the postcard path and the day lookup use it.
inline void parsePortTitle(const QString &title, QString *portName, QString *country)
{
    const int comma = title.lastIndexOf(QLatin1Char(','));
    if (comma < 0) {
        *portName = title.trimmed();
        country->clear();
    } else {
        *portName = title.left(comma).trimmed();
        *country = title.mid(comma + 1).trimmed();
    }
}

} // namespace tpchannel
