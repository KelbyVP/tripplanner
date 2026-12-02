#pragma once

#include "capture/DriveTransport.h"

#include <QHash>
#include <QSet>
#include <QString>

/// targets.json for one backup root. The controller decides; this file only
/// reads and writes the rows.
class DriveTargetStore
{
public:
    explicit DriveTargetStore(QString root);

    void save(const QHash<QString, DriveBackupTarget> &targets,
              const QSet<QString> &declined) const;
    void load(QHash<QString, DriveBackupTarget> *targets,
              QSet<QString> *declined) const;

private:
    QString m_root;
};
