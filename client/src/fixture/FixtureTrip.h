#pragma once

#include <QHash>
#include <QObject>
#include <QString>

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
    const QHash<QString, ArtworkEntry> &manifest() const { return m_manifest; }

    /// Loads artwork_manifest.json. A missing or unparseable file returns
    /// false and leaves the table empty. Never throws.
    bool loadManifest(const QString &path);
    ArtworkEntry manifestEntry(const QString &key) const;

signals:
    void tripChanged();

private:
    void apply(const QJsonObject &object);

    TripData m_data;
    QHash<QString, ArtworkEntry> m_manifest;
};
