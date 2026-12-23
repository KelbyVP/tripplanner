#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QString>

namespace PlanTripStore {

QJsonObject readTripSection(const QString &storageDir,
                            const QString &fileName,
                            const QString &tripId);

bool writeTripSection(const QString &storageDir,
                      const QString &fileName,
                      const QString &tripId,
                      const QJsonObject &section);

QJsonArray readTripArray(const QString &storageDir,
                         const QString &fileName,
                         const QString &tripId);

bool writeTripArray(const QString &storageDir,
                    const QString &fileName,
                    const QString &tripId,
                    const QJsonArray &items);

} // namespace PlanTripStore
