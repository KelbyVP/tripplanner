#pragma once

#ifndef TP_ASSET_CHANNEL_H_INCLUDED
#include "AssetChannel.h"
#endif

#include <QDate>
#include <QString>

namespace AssetKeys {
QString slugPart(const QString &value);
QString quoteFilter(const QString &value);
QString daySubjectKey(const QString &country, const QString &placeName);
QString occasionSubjectKey(const QString &uniqueId);
QString occasionSubjectKey(const QString &dayId, const QString &start, const QString &label);
QString getUniqueID(const QString &occasionId);
QString startFromTime(const QString &time);
QString captionSubjectKey(const QDate &date);
}

namespace AssetJobs {
AssetJob postcardHero(const QDate &date, const QString &portTitle);
AssetJob postcardPrefetch(const QDate &date, const QString &portTitle);
AssetJob occasion(const QString &occasionId, const QString &dayId,
                  const QString &start, const QString &label, const QString &scope);
AssetJob captionHero(const QDate &date);
}
