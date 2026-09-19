#pragma once

#include <QObject>
#include <QString>

class UpdateApplier : public QObject
{
    Q_OBJECT

public:
    explicit UpdateApplier(QObject *parent = nullptr);

    static bool applyPackage(const QString &packagePath, QString *errorOut = nullptr);
    static QString targetDownloadPath(const QString &version);
};
