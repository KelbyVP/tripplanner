#pragma once

#include <QHash>
#include <QJsonObject>
#include <QString>

// Device-local category overrides. The colour table stays on SkinCategoryMap.
// An empty root does no I/O.
class SkinOverrideStore
{
public:
    explicit SkinOverrideStore(const QString &storeRoot);

    void setStoreRoot(const QString &storeRoot);
    QString filePath() const;

    QHash<QString, QString> load() const;
    bool save(const QJsonObject &categories) const;

private:
    QString m_root;
};
