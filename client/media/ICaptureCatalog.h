#pragma once

#include "media/CaptureRecord.h"

#include <QPair>
#include <QString>
#include <QVector>

/// The catalog port faces and screening read. Capture keeps the ledger.
class ICaptureCatalog
{
public:
    virtual ~ICaptureCatalog() = default;
    virtual QVector<CaptureRecord> listVisible() const = 0;
    virtual int setScreenVerdicts(const QVector<QPair<QString, ScreenVerdict>> &verdicts) = 0;
    virtual QString mediaRoot() const = 0;
};
