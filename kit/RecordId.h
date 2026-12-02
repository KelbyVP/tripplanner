#pragma once

#include <QString>
#include <QUuid>

/// A new row id. Braces off, so the string matches the ids already stored.
inline QString newRecordId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}
