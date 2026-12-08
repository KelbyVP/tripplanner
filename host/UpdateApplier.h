#pragma once

#include "UpdateService.h"

#include <QObject>
#include <QString>
#include <QUrl>

class UpdateApplier : public QObject
{
    Q_OBJECT

public:
    explicit UpdateApplier(QObject *parent = nullptr);

    static bool applyPackage(const QString &packagePath, QString *errorOut = nullptr);
    static bool applyWindowsPackage(const QString &packagePath,
                                    QString *errorOut = nullptr,
                                    bool dryRun = false);
    static QString sanitizeVersionToken(const QString &version);
    static QString targetDownloadPath(const QString &version,
                                      const QUrl &artifactUrl = QUrl(),
                                      UpdatePlatform platform = UpdateService::currentPlatform());
};
