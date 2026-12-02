#pragma once

#include "PackViewModel.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QVector>

struct PackRows {
    QVector<PackLineView> lines;
    QVector<PackLeaveView> leave;
    QVector<PackGapView> gaps;
    QString travelerLabel;
    bool hasOtherTraveler{false};
    QString emptyKind;
};

namespace PackRowsBuilder {

PackRows build(const QJsonArray &plans, const QJsonObject &states, const QString &travelerId);

}
