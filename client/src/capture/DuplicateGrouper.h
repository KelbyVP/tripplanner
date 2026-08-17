#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QString>
#include <QVector>

struct GroupableFrame {
    QString id;
    QString filename;
    QDateTime instant;
    bool isVideo{false};
    QByteArray thumbnail;
    QByteArray hashBits;
    qint64 byteSize{0};
};

struct DuplicateGroup {
    QVector<QString> memberIds;
};

/// Thumbnail-only blockhash. Video never groups.
class DuplicateGrouper
{
public:
    QVector<DuplicateGroup> group(const QVector<GroupableFrame> &frames) const;
    static int hamming(const QByteArray &a, const QByteArray &b);
    static QByteArray hashThumbnail(const QByteArray &encoded);
    static bool prefixMatch(const QString &a, const QString &b);
};
