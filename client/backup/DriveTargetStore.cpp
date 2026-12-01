#include "backup/DriveTargetStore.h"

#include "JsonFileStore.h"

#include <QDir>
#include <QJsonObject>

DriveTargetStore::DriveTargetStore(QString root)
    : m_root(std::move(root))
{
}

void DriveTargetStore::save(const QHash<QString, DriveBackupTarget> &targets,
                            const QSet<QString> &declined) const
{
    QJsonObject doc;
    for (auto it = targets.constBegin(); it != targets.constEnd(); ++it)
        doc.insert(it.key(), it.value().toJson());
    for (const QString &scopeId : declined)
        doc.insert(scopeId, QJsonObject{{QStringLiteral("declined"), true}});
    JsonFileStore::write(QDir(m_root).filePath(QStringLiteral("targets.json")), doc);
}

void DriveTargetStore::load(QHash<QString, DriveBackupTarget> *targets,
                            QSet<QString> *declined) const
{
    if (!targets || !declined)
        return;
    targets->clear();
    declined->clear();
    QJsonObject doc;
    if (!JsonFileStore::read(QDir(m_root).filePath(QStringLiteral("targets.json")), &doc))
        return;
    for (auto it = doc.begin(); it != doc.end(); ++it) {
        const QString scopeId = it.key();
        if (scopeId.isEmpty())
            continue;
        const QJsonObject row = it.value().toObject();
        if (row.value(QStringLiteral("declined")).toBool(false)) {
            declined->insert(scopeId);
            continue;
        }
        DriveBackupTarget target;
        target.scopeId = scopeId;
        target.provider = row.value(QStringLiteral("provider")).toString();
        target.accountId = row.value(QStringLiteral("account_id")).toString();
        target.folderId = row.value(QStringLiteral("folder_id")).toString();
        target.tokenRef = row.value(QStringLiteral("token_ref")).toString();
        target.encrypt = row.value(QStringLiteral("encrypt")).toBool();
        target.keyRef = row.value(QStringLiteral("key_ref")).toString();
        targets->insert(scopeId, target);
    }
}
