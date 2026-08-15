#pragma once

#include "ArtworkTransport.h"

#include <QHash>
#include <QJsonObject>
#include <QString>

/// Shared list / download / create / poll loop for one postcard subject.
/// Days (hero) and occasions both call ensure(); only a primary job
/// may change artworkState and cachedFileUrl.
class ArtworkEnsure
{
public:
    struct Host {
        ArtworkTransport *transport = nullptr;
        QString *baseUrl = nullptr;
        QString *token = nullptr;
        QString *userId = nullptr;
        QString *cacheRoot = nullptr;
        int *pollIntervalMs = nullptr;
        int *pollTimeoutMs = nullptr;
        QHash<QString, QString> *cachedByKey = nullptr;
        QString *cachedFileUrl = nullptr;
        QString *state = nullptr;
        QString *lastError = nullptr;
        QString *subjectKey = nullptr;
        QString *subjectId = nullptr;
        QString *subjectCollection = nullptr;
        QString *role = nullptr;
        QString *scope = nullptr;
    };

    struct Job {
        QString collection;
        QString subjectId;
        QString subjectKey;
        QString role;
        QString scope;
        bool primary = false;
    };

    explicit ArtworkEnsure(Host host);

    /// Returns the subject key used for this job (after any server adopt),
    /// even if a primary day poll is restored afterwards.
    QString ensure(const Job &job);
    void tick();
    bool isPolling() const;
    void endPoll();
    const Job &job() const { return m_job; }

    static QString slugPart(const QString &value);
    static QString quoteFilter(const QString &value);
    static QString daySubjectKey(const QString &country, const QString &portName);
    /// Unique id assigned when the occasion row is added. Never derived from
    /// kind, label, or port name.
    static QString getUniqueID(const QString &occasionId);
    static QString occasionSubjectKey(const QString &uniqueId);
    static QString occasionSubjectKey(const QString &dayId, const QString &start,
                                      const QString &label);
    static QString startFromTime(const QString &time);

private:
    Host m_host;
    Job m_job;
    bool m_polling{false};
    int m_pollElapsedMs{0};

    void bindJob(const Job &job);
    ArtworkReply listArtworks();
    void applyLiveRow(const QJsonObject &live);
    void beginPoll();
    void createRequested();
    void persistPending();
    void adoptSubjectKey(const QString &key);
    static bool uniqueConflict(const ArtworkReply &reply);
};
