#pragma once

#include <QDate>
#include <QHash>
#include <QObject>
#include <QString>
#include <QVector>

#include "ArtworkManifest.h"
#include "CaptionsManifest.h"
#include "DayCursor.h"
#include "IClock.h"
#include "TripData.h"

#include <QJsonArray>

class QJsonObject;

struct ParsedTripPayload {
    TripHeader header;
    QVector<TripData> days;
    QJsonArray packingPlans;
    bool valid{false};
};
Q_DECLARE_METATYPE(ParsedTripPayload)

/// The design fixture. A loader, not a presentation layer.
class FixtureTrip : public QObject
{
    Q_OBJECT

public:
    explicit FixtureTrip(QObject *parent);

    /// The date `indexOfLiveDate` treats as today. Defaults to `systemClock()`.
    void setClock(IClock &clock);

    /// The one fixture the application shares, loaded on first use.
    static FixtureTrip *instance();

    /// Opens a filesystem path or a qrc path. One I/O path.
    bool load(const QString &path);

    /// Asynchronously parses fixture off the GUI thread and emits tripChanged() when ready.
    void loadAsync(const QString &path);

    /// Projects a catalog trip entry onto the fallback calendar. A non-empty
    /// `fixtureKey` loads that fixture file. The calendar already on screen is
    /// kept only when it is that same file. An empty key synthesizes day rows
    /// across `[start, end]`.
    void applyCatalogTrip(const QString &id, const QString &name, const QString &kind,
                          const QDate &start, const QDate &end,
                          const QString &fixtureKey = QString(),
                          const QString &vehicleName = QString());

    const TripData &data() const { return m_data; }
    const QVector<TripData> &days() const { return m_days; }
    const QHash<QString, ArtworkEntry> &manifest() const { return m_artwork.entries(); }
    const QHash<QString, CaptionEntry> &captionsManifest() const { return m_captions.entries(); }
    const QJsonArray &packingPlans() const { return m_packingPlans; }

    bool selectDate(QDate date);
    bool selectPrevDay();
    bool selectNextDay();
    bool selectLiveDay();
    bool canGoPrev() const;
    bool canGoNext() const;
    bool isLiveDay() const;

    /// Loads artwork_manifest.json. A missing or unparseable file returns
    /// false and leaves the table empty. Never throws.
    bool loadManifest(const QString &path);
    ArtworkEntry manifestEntry(const QString &key) const;

    /// Loads captions_manifest.json. Does not touch the artwork map.
    /// A missing or unparseable file returns false and leaves captions empty.
    bool loadCaptionsManifest(const QString &path);
    CaptionEntry captionEntry(const QDate &date) const;

public slots:
    void applyParsedPayload(const ParsedTripPayload &payload);

signals:
    void tripChanged();

private:
    void apply(const QJsonObject &object);
    void project();

    IClock *m_clock{&systemClock()};
    TripData m_data;
    TripHeader m_header;
    QVector<TripData> m_days;
    DayCursor m_cursor;
    ArtworkManifest m_artwork;
    CaptionsManifest m_captions;
    QJsonArray m_packingPlans;
    QString m_lastFixturePath;
    bool m_synthesized{false};
};
