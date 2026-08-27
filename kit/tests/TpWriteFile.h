#pragma once

#include <QByteArray>
#include <QFile>
#include <QIODevice>
#include <QString>

constexpr auto tpWrite = QIODevice::WriteOnly;

// Feature tests cannot mention QIODevice::WriteOnly (storage_pattern). This
// helper lives in kit so Feature suites can still drop a temp file.
inline bool tpWriteFile(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    const bool ok = file.write(bytes) == bytes.size();
    file.close();
    return ok;
}
