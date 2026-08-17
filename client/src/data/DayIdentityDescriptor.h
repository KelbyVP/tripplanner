#pragma once

#include "AssetDescriptor.h"
#include "DayIdentity.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QUrlQuery>

/// Pull-only day-identity descriptor. AssetChannel runs it. No new class.
AssetDescriptor dayIdentityDescriptor();

QUrlQuery dayIdentityTripListQuery();
QUrlQuery dayIdentityDaysQuery(const QString &tripId, int page);

/// First reservation match, else the only row, else empty.
QJsonObject pickDayIdentityTrip(const QJsonArray &items, const QString &reservation);

/// Record body or first items[] row. Empty id is a miss.
QJsonObject dayIdentityTripFromReply(const QJsonObject &body);
bool dayIdentityTripOk(const QJsonObject &trip);

/// List totalPages. Missing or below 1 is one page.
int dayIdentityTotalPages(const QJsonObject &body);
