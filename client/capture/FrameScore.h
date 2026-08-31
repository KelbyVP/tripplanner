#pragma once

#include <QDateTime>
#include <QImage>
#include <QString>
#include <QStringList>
#include <QVector>

struct FrameScoreInput {
    QString id;
    double laplacian{0};
    qint64 bytes{0};
    QDateTime instant;
    bool closedEye{false};
};

struct FrameSuggestion {
    QString suggestedId;
    QStringList listedIds;
};

double laplacianVariance(const QImage &thumb);
FrameSuggestion suggestFrames(const QVector<FrameScoreInput> &frames);
