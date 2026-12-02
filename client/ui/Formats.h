#pragma once

#include "core/RepoTypes.h"

#include <QAbstractItemModel>
#include <QModelIndex>
#include <QPair>
#include <QString>

namespace Formats {

QPair<QString, QString> splitReason(const QString &reason);
bool rowIsAddressable(const QModelIndex &index, const QAbstractItemModel *model, int count);
bool isLandDay(const DayRow &day);

}
