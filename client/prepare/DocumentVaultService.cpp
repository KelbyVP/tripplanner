#include "prepare/DocumentVaultService.h"
#include "prepare/TaskInboxService.h"

#include "AppPaths.h"
#include "JsonFileStore.h"
#include "RecordId.h"

#include <QJsonArray>

QString DocumentVaultService::defaultSourceCitation()
{
    return QStringLiteral("Official border guidance ") + QChar(0x00B7)
        + QStringLiteral(" observed 2026-09");
}

QString DocumentVaultService::defaultWatchRuleLine()
{
    return QStringLiteral("365d / 180d");
}

QString VaultDocument::maskNumber(const QString &rawNumber)
{
    const QString trimmed = rawNumber.trimmed();
    if (trimmed.isEmpty())
        return {};
    if (trimmed.startsWith(QLatin1Char('*')) || trimmed.startsWith(QChar(0x2022)))
        return trimmed;
    if (trimmed.size() <= 4)
        return QString(4, QChar(0x2022)) + trimmed;
    return QString(4, QChar(0x2022)) + trimmed.right(4);
}

QJsonObject VaultDocument::toJson() const
{
    QJsonObject obj;
    obj.insert(QStringLiteral("id"), id);
    obj.insert(QStringLiteral("traveler"), traveler);
    obj.insert(QStringLiteral("docType"), docType);
    obj.insert(QStringLiteral("nationality"), nationality);
    obj.insert(QStringLiteral("numberMasked"), numberMasked);
    obj.insert(QStringLiteral("expiresOnIso"), expiresOnIso);
    obj.insert(QStringLiteral("watchRuleLine"), watchRuleLine);
    obj.insert(QStringLiteral("confirmedOnIso"), confirmedOnIso);
    obj.insert(QStringLiteral("sourceCitation"), sourceCitation);
    return obj;
}

VaultDocument VaultDocument::fromJson(const QJsonObject &obj)
{
    VaultDocument doc;
    doc.id = obj.value(QStringLiteral("id")).toString().trimmed();
    doc.traveler = obj.value(QStringLiteral("traveler")).toString().trimmed();
    doc.docType = obj.value(QStringLiteral("docType")).toString(QStringLiteral("passport")).trimmed().toLower();
    doc.nationality = obj.value(QStringLiteral("nationality")).toString(QStringLiteral("US")).trimmed().toUpper();
    doc.numberMasked = maskNumber(obj.value(QStringLiteral("numberMasked")).toString());
    doc.expiresOnIso = obj.value(QStringLiteral("expiresOnIso")).toString().trimmed();
    doc.watchRuleLine = obj.value(QStringLiteral("watchRuleLine")).toString(DocumentVaultService::defaultWatchRuleLine());
    doc.confirmedOnIso = obj.value(QStringLiteral("confirmedOnIso")).toString().trimmed();
    doc.sourceCitation = obj.value(QStringLiteral("sourceCitation")).toString(DocumentVaultService::defaultSourceCitation());
    return doc;
}

DocumentVaultService::DocumentVaultService(QObject *parent)
    : QObject(parent)
{
}

DocumentVaultService::DocumentVaultService(const QString &storagePath,
                                           TaskInboxService *inbox,
                                           QObject *parent)
    : QObject(parent)
    , m_storagePath(storagePath.trimmed())
    , m_inbox(inbox)
{
    if (!m_storagePath.isEmpty())
        loadFromDisk();
    syncStandingWatches();
}

QString DocumentVaultService::defaultStoragePath()
{
    return AppPaths::appData() + QStringLiteral("/prepare_documents.json");
}

void DocumentVaultService::setStoragePath(const QString &path)
{
    const QString trimmed = path.trimmed();
    if (m_storagePath == trimmed)
        return;
    m_storagePath = trimmed;
    loadFromDisk();
    syncStandingWatches();
    emit documentsChanged();
}

void DocumentVaultService::setTaskInbox(TaskInboxService *inbox)
{
    if (m_inbox == inbox)
        return;
    m_inbox = inbox;
    syncStandingWatches();
}

void DocumentVaultService::setReferenceDate(const QDate &date)
{
    m_referenceDate = date;
    syncStandingWatches();
}

QDate DocumentVaultService::referenceDate() const
{
    return m_referenceDate.isValid() ? m_referenceDate : QDate::currentDate();
}

QString DocumentVaultService::normalizeDocType(const QString &docType)
{
    const QString cleaned = docType.trimmed().toLower();
    if (cleaned == QLatin1String("visa")
        || cleaned == QLatin1String("insurance")
        || cleaned == QLatin1String("vaccination")) {
        return cleaned;
    }
    return QStringLiteral("passport");
}

QString DocumentVaultService::upsertDocument(const VaultDocument &doc)
{
    if (doc.traveler.trimmed().isEmpty())
        return {};

    VaultDocument normalized = doc;
    if (normalized.id.trimmed().isEmpty())
        normalized.id = newPbRecordId();
    else
        normalized.id = normalized.id.trimmed();

    normalized.traveler = normalized.traveler.trimmed();
    normalized.docType = normalizeDocType(normalized.docType);
    normalized.nationality = normalized.nationality.trimmed().isEmpty()
        ? QStringLiteral("US")
        : normalized.nationality.trimmed().toUpper();
    normalized.numberMasked = VaultDocument::maskNumber(normalized.numberMasked);
    if (normalized.watchRuleLine.trimmed().isEmpty())
        normalized.watchRuleLine = defaultWatchRuleLine();
    if (normalized.sourceCitation.trimmed().isEmpty())
        normalized.sourceCitation = defaultSourceCitation();

    const QDate exp = QDate::fromString(normalized.expiresOnIso.trimmed().left(10), Qt::ISODate);
    normalized.expiresOnIso = exp.isValid() ? exp.toString(Qt::ISODate) : QString();

    if (normalized.confirmedOnIso.trimmed().isEmpty()) {
        normalized.confirmedOnIso = referenceDate().toString(Qt::ISODate);
    } else {
        const QDate conf = QDate::fromString(normalized.confirmedOnIso.trimmed().left(10), Qt::ISODate);
        normalized.confirmedOnIso = conf.isValid()
            ? conf.toString(Qt::ISODate)
            : referenceDate().toString(Qt::ISODate);
    }

    bool replaced = false;
    for (int i = 0; i < m_docs.size(); ++i) {
        if (m_docs.at(i).id == normalized.id) {
            m_docs[i] = normalized;
            replaced = true;
            break;
        }
    }
    if (!replaced)
        m_docs.append(normalized);

    saveToDisk();
    syncStandingWatches();
    emit documentsChanged();
    return normalized.id;
}

QString DocumentVaultService::addDocument(const QString &traveler,
                                          const QString &docType,
                                          const QString &nationality,
                                          const QString &rawOrMaskedNumber,
                                          const QString &expiresOnIso,
                                          const QString &confirmedOnIso)
{
    VaultDocument doc;
    doc.traveler = traveler;
    doc.docType = docType;
    doc.nationality = nationality;
    doc.numberMasked = rawOrMaskedNumber;
    doc.expiresOnIso = expiresOnIso;
    doc.watchRuleLine = defaultWatchRuleLine();
    doc.confirmedOnIso = confirmedOnIso;
    doc.sourceCitation = defaultSourceCitation();
    return upsertDocument(doc);
}

bool DocumentVaultService::confirmDocument(const QString &id, const QDate &onDate)
{
    const QString target = id.trimmed();
    for (int i = 0; i < m_docs.size(); ++i) {
        if (m_docs.at(i).id == target) {
            const QDate stamp = onDate.isValid() ? onDate : referenceDate();
            m_docs[i].confirmedOnIso = stamp.toString(Qt::ISODate);
            saveToDisk();
            emit documentsChanged();
            return true;
        }
    }
    return false;
}

bool DocumentVaultService::removeDocument(const QString &id)
{
    const QString target = id.trimmed();
    for (int i = 0; i < m_docs.size(); ++i) {
        if (m_docs.at(i).id == target) {
            m_docs.removeAt(i);
            if (m_inbox)
                m_inbox->removeStandingWatchesWithPrefix(QStringLiteral("watch_") + target + QStringLiteral("_"));
            saveToDisk();
            emit documentsChanged();
            return true;
        }
    }
    return false;
}

void DocumentVaultService::syncStandingWatches()
{
    if (!m_inbox)
        return;

    for (const VaultDocument &doc : m_docs) {
        const QDate expiry = QDate::fromString(doc.expiresOnIso.left(10), Qt::ISODate);
        if (!expiry.isValid())
            continue;

        const QString watch365Id = QStringLiteral("watch_") + doc.id + QStringLiteral("_365d");
        const QString watch180Id = QStringLiteral("watch_") + doc.id + QStringLiteral("_180d");
        const QString title365 = doc.traveler + QStringLiteral(" ") + doc.docType
            + QStringLiteral(" 365d renewal watch");
        const QString title180 = doc.traveler + QStringLiteral(" ") + doc.docType
            + QStringLiteral(" 180d validity action");

        m_inbox->upsertStandingWatch(watch365Id, title365, doc.traveler,
                                     expiry.addDays(-365).toString(Qt::ISODate));
        m_inbox->upsertStandingWatch(watch180Id, title180, doc.traveler,
                                     expiry.addDays(-180).toString(Qt::ISODate));
    }
}

QVector<VaultDocument> DocumentVaultService::documentsForTraveler(const QString &traveler) const
{
    const QString target = traveler.trimmed();
    QVector<VaultDocument> out;
    for (const VaultDocument &doc : m_docs) {
        if (target.isEmpty() || doc.traveler.compare(target, Qt::CaseInsensitive) == 0)
            out.append(doc);
    }
    return out;
}

VaultDocument DocumentVaultService::documentById(const QString &id) const
{
    const QString target = id.trimmed();
    for (const VaultDocument &doc : m_docs) {
        if (doc.id == target)
            return doc;
    }
    return {};
}

VaultDocument DocumentVaultService::primaryPassport(const QString &traveler) const
{
    const QString target = traveler.trimmed();
    for (const VaultDocument &doc : m_docs) {
        if (doc.docType != QLatin1String("passport"))
            continue;
        if (target.isEmpty() || doc.traveler.compare(target, Qt::CaseInsensitive) == 0)
            return doc;
    }
    return {};
}

QStringList DocumentVaultService::travelers() const
{
    QStringList names;
    for (const VaultDocument &doc : m_docs) {
        bool exists = false;
        for (const QString &seen : names) {
            if (seen.compare(doc.traveler, Qt::CaseInsensitive) == 0) {
                exists = true;
                break;
            }
        }
        if (!exists && !doc.traveler.isEmpty())
            names.append(doc.traveler);
    }
    return names;
}

void DocumentVaultService::loadFromDisk()
{
    m_docs.clear();
    if (m_storagePath.isEmpty())
        return;
    QJsonObject root;
    if (!JsonFileStore::read(m_storagePath, &root))
        return;
    const QJsonArray arr = root.value(QStringLiteral("documents")).toArray();
    for (const QJsonValue &val : arr) {
        const VaultDocument doc = VaultDocument::fromJson(val.toObject());
        if (!doc.id.isEmpty() && !doc.traveler.isEmpty())
            m_docs.append(doc);
    }
}

void DocumentVaultService::saveToDisk() const
{
    if (m_storagePath.isEmpty())
        return;
    QJsonArray arr;
    for (const VaultDocument &doc : m_docs)
        arr.append(doc.toJson());
    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("documents"), arr);
    JsonFileStore::write(m_storagePath, root);
}
