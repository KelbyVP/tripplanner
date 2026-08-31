#pragma once

#include <QByteArray>
#include <QString>

QString sha256Hex(const QByteArray &bytes);
QString sha256File(const QString &path);
