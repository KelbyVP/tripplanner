#pragma once

#include <QRandomGenerator>
#include <QString>
#include <QUuid>

/// A new UUID row id (used by local capture & face indexes).
inline QString newRecordId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

/// A new 15-character lowercase alphanumeric row id matching PocketBase's
/// native record id constraint (`/^[a-z0-9]{15}$/`).
inline QString newPbRecordId()
{
    static const char kChars[] = "abcdefghijklmnopqrstuvwxyz0123456789";
    QString out;
    out.reserve(15);
    for (int i = 0; i < 15; ++i) {
        const int idx = QRandomGenerator::global()->bounded(static_cast<int>(sizeof(kChars) - 1));
        out.append(QLatin1Char(kChars[idx]));
    }
    return out;
}

inline bool isPbRecordId(const QString &id)
{
    if (id.size() != 15)
        return false;
    for (QChar ch : id) {
        const ushort u = ch.unicode();
        const bool lower = (u >= 'a' && u <= 'z');
        const bool digit = (u >= '0' && u <= '9');
        if (!lower && !digit)
            return false;
    }
    return true;
}
