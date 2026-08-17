#pragma once

#include <QDateTime>
#include <QImage>
#include <QString>
#include <QVector>

struct ScoredFrame {
    QString id;
    double laplacian{0};
    qint64 bytes{0};
    QDateTime instant;
    bool closedEye{false};
};

/// Stage 2: Laplacian variance, then bytes, then later instant.
class FrameScore
{
public:
    static double laplacianVariance(const QImage &thumb);
    static QString suggest(QVector<ScoredFrame> frames);
};
