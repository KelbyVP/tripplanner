#pragma once

#include <QDate>
#include <QString>

/// Pure subject keys for artwork and captions. Golden-tested. The strings are
/// what the cache files and the server rows are named, so a change here
/// orphans plates.
class SubjectKeys
{
public:
    static QString slugPart(const QString &value);
    static QString quoteFilter(const QString &value);
    static QString daySubjectKey(const QString &country, const QString &portName);
    static QString getUniqueID(const QString &occasionId);
    static QString occasionSubjectKey(const QString &uniqueId);
    static QString occasionSubjectKey(const QDate &date, const QString &start,
                                      const QString &label);
    /// Display time ("3:57 PM", or an unpadded "9:00") to a 24-hour key
    /// fragment. Not a clock: TimeDomain::parseShipHhmm rejects the values
    /// this tolerates, and a stricter parse would change keys.
    static QString startFromTime(const QString &time);
};
