#pragma once

#include <QDate>
#include <QJsonObject>
#include <QLatin1StringView>
#include <QString>

/// One request the channel will run.
struct AssetJob {
    enum class Kind { Primary, Prefetch, Occasion, RetryPending, PrefetchOccasionList };
    Kind kind{Kind::Primary};
    QDate date;
    QString portTitle;
    QString country;
    QString portName;
    QString occasionId;
    QString dayId;
    QString start;
    QString label;
    QString scope;
    QString subjectKey;
    bool primary{true};
    bool allowPoll{true};
};

using FilterFn = QString (*)(const AssetJob &);
using KeyFn = QString (*)(const AssetJob &);
using ProjectFn = QString (*)(const QJsonObject &);

struct AssetCacheOps {
    QString (*load)(const QString &root, const QString &key);
    void (*store)(const QString &root, const QString &key, const QString &value);
};
using CacheRef = AssetCacheOps;

struct AssetDescriptor {
    QLatin1StringView name;
    QLatin1StringView collection;
    bool readOnly;
    bool binaryPayload;
    FilterFn filter;
    KeyFn subjectKey;
    ProjectFn project;
    CacheRef cache;
    int refreshMs;
};

extern const AssetDescriptor kArtworkDescriptor;
extern const AssetDescriptor kCaptionDescriptor;
