#pragma once

#include <QDate>
#include <QHash>
#include <QObject>
#include <QString>
#include <QVector>

#include "TripData.h"

class QJsonObject;

/// The design fixture. A loader, not a presentation layer.
class FixtureTrip : public QObject
{
    Q_OBJECT

public:
    explicit FixtureTrip(QObject *parent);

    /// The one fixture the application shares, loaded on first use.
    static FixtureTrip *instance();

    /// Opens a filesystem path or a qrc path. One I/O path.
    bool load(const QString &path);

    const TripData &data() const { return m_data; }
    const QVector<TripData> &days() const { return m_days; }
    const QHash<QString, ArtworkEntry> &manifest() const { return m_manifest; }

    void selectPrevDay();
    void selectNextDay();
    void selectLiveDay();
    bool canGoPrev() const;
    bool canGoNext() const;
    bool isLiveDay() const;

    /// Loads artwork_manifest.json. A missing or unparseable file returns
    /// false and leaves the table empty. Never throws.
    bool loadManifest(const QString &path);
    ArtworkEntry manifestEntry(const QString &key) const;

signals:
    void tripChanged();

private:
    void apply(const QJsonObject &object);
    void project();
    int indexOfLiveDate() const;

    TripData m_data;
    TripHeader m_header;
    QVector<TripData> m_days;
    int m_selected{0};
    QHash<QString, ArtworkEntry> m_manifest;
};
