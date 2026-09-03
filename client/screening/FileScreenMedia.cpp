#include "screening/FileScreenMedia.h"

#include <QFile>

QByteArray FileScreenMedia::bytes(const QString &absolutePath) const
{
    if (absolutePath.isEmpty())
        return {};
    QFile file(absolutePath);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

QVector<QByteArray> FileScreenMedia::frames(const QString &absolutePath,
                                            const QVector<int> &timesMs) const
{
    // The times are computed and passed even though nothing decodes them yet,
    // so the call site is the finished one and only this body is standing in.
    Q_UNUSED(absolutePath);
    Q_UNUSED(timesMs);
    return {};
}
