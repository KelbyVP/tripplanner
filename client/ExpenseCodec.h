#pragma once

#include "ExpenseStore.h"

#include <QJsonObject>
#include <QStringList>

namespace ExpenseCodec {

QStringList cleanParticipantList(const QStringList &raw);
QJsonObject encode(const ExpenseEntry &entry);
ExpenseEntry decode(const QJsonObject &obj);

} // namespace ExpenseCodec
