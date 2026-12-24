#pragma once

#include <QDate>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>

class TaskInboxService;

struct VaultDocument {
    QString id;
    QString traveler;
    QString docType{QStringLiteral("passport")};
    QString nationality{QStringLiteral("US")};
    QString numberMasked;
    QString expiresOnIso;
    QString watchRuleLine{QStringLiteral("365d / 180d")};
    QString confirmedOnIso;
    QString sourceCitation;

    QJsonObject toJson() const;
    static VaultDocument fromJson(const QJsonObject &obj);
    static QString maskNumber(const QString &rawNumber);
};

class DocumentVaultService : public QObject
{
    Q_OBJECT

public:
    explicit DocumentVaultService(QObject *parent = nullptr);
    explicit DocumentVaultService(const QString &storagePath,
                                  TaskInboxService *inbox = nullptr,
                                  QObject *parent = nullptr);

    static QString defaultStoragePath();
    static QString defaultSourceCitation();
    static QString defaultWatchRuleLine();

    void setStoragePath(const QString &path);
    QString storagePath() const { return m_storagePath; }

    void setTaskInbox(TaskInboxService *inbox);
    TaskInboxService *taskInbox() const { return m_inbox; }

    void setReferenceDate(const QDate &date);
    QDate referenceDate() const;

    QString upsertDocument(const VaultDocument &doc);
    QString addDocument(const QString &traveler,
                        const QString &docType,
                        const QString &nationality,
                        const QString &rawOrMaskedNumber,
                        const QString &expiresOnIso,
                        const QString &confirmedOnIso = {});

    bool confirmDocument(const QString &id, const QDate &onDate = {});
    bool removeDocument(const QString &id);

    void syncStandingWatches();

    QVector<VaultDocument> documents() const { return m_docs; }
    QVector<VaultDocument> documentsForTraveler(const QString &traveler) const;
    VaultDocument documentById(const QString &id) const;
    VaultDocument primaryPassport(const QString &traveler = {}) const;
    QStringList travelers() const;

signals:
    void documentsChanged();

private:
    void loadFromDisk();
    void saveToDisk() const;
    static QString normalizeDocType(const QString &docType);

    QString m_storagePath;
    QDate m_referenceDate;
    TaskInboxService *m_inbox{nullptr};
    QVector<VaultDocument> m_docs;
};
