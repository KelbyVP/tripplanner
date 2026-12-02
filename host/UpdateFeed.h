#pragma once

#include "UpdateService.h"

#include <QByteArray>
#include <QString>

// Parses latest.json into the update record the service used to read inline.
namespace UpdateFeed {

bool fromManifest(const QByteArray &bytes, UpdateInfo *info, QString *error);

}
