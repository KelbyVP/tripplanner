#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QString>
#include <QVector>

struct HashFrame {
    QString id;
    QString filename;
    QDateTime instant;
    QByteArray hash;
    bool isVideo{false};
    QByteArray thumbnail;
    QByteArray fullBytes;
};

struct DuplicateGroup {
    QVector<QString> ids;
    QString suggestedId;
};

struct GroupDecodeStats {
    int thumbnailDecodes{0};
    int fullDecodes{0};
    int fullBytesReads{0};
};

QByteArray blockHashFromRgba(const unsigned char *rgba, int width, int height);
int hammingDistance(const QByteArray &a, const QByteArray &b);
bool filenamePrefixMatch(const QString &a, const QString &b);
QVector<DuplicateGroup> groupDuplicates(const QVector<HashFrame> &frames,
                                        GroupDecodeStats *stats = nullptr);
