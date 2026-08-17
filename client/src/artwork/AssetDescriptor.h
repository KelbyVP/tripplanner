#pragma once

#include <QDate>
#include <QJsonArray>
#include <QJsonObject>
#include <QLatin1StringView>
#include <QString>
#include <QUrlQuery>

class AssetCache;

/// One fetch subject. The channel copies this into an AssetJob.
struct SubjectRef {
    QString collection;
    QString id;
    QString key;
    QString role;
    QString scope;
    QDate date;
    QString country;
    QString portName;
    QString start;
    QString label;
    QString parentId;
    bool primary = false;
};

/// Pure projection of a list reply. The channel does not parse rows itself.
struct AssetProjection {
    QJsonObject live;
    QJsonObject inFlight;
    QJsonObject terminal;
    QString text;
    QString imageName;
    QString imageSha;
    QString recordId;
    QString adoptedKey;
    int width = 0;
    int height = 0;
};

/// Handle a descriptor binds. Brief 10 points this at its own store.
struct CacheRef {
    AssetCache *store = nullptr;
};

using FilterFn = QUrlQuery (*)(const SubjectRef &);
using KeyFn = QString (*)(const SubjectRef &);
using ProjectFn = AssetProjection (*)(const QJsonArray &);

/// Pull-only description of one subject type. A new type is a new value.
struct AssetDescriptor {
    QLatin1StringView name;
    QLatin1StringView collection;
    bool readOnly = false;
    FilterFn filter = nullptr;
    KeyFn subjectKey = nullptr;
    ProjectFn project = nullptr;
    CacheRef cache;
    int refreshMs = 5000;
    bool binaryPayload = false;
};

namespace AssetKeys {
QString slugPart(const QString &value);
QString quoteFilter(const QString &value);
QString daySubjectKey(const QString &country, const QString &portName);
QString getUniqueID(const QString &occasionId);
QString occasionSubjectKey(const QString &uniqueId);
QString occasionSubjectKey(const QString &dayId, const QString &start,
                           const QString &label);
QString startFromTime(const QString &time);
void parsePortTitle(const QString &title, QString *portName, QString *country);
} // namespace AssetKeys

AssetDescriptor artworkDescriptor();
AssetDescriptor captionDescriptor();
