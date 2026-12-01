#include "PackReader.h"

#include <QFile>
#include <QJsonParseError>

namespace {

PackRead failed(const QString &error)
{
    PackRead read;
    read.error = error;
    return read;
}

} // namespace

PackRead PackReader::parse(const QByteArray &bytes)
{
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(bytes, &parseError);
    if (parseError.error != QJsonParseError::NoError)
        return failed(QStringLiteral("invalid JSON: ") + parseError.errorString());
    if (!document.isObject())
        return failed(QStringLiteral("pack is not a JSON object"));
    PackRead read;
    read.document = document;
    return read;
}

PackRead PackReader::load(const QString &path)
{
    QFile file(path);
    if (!file.exists())
        return failed(QStringLiteral("pack file is missing: ") + path);
    if (!file.open(QIODevice::ReadOnly))
        return failed(QStringLiteral("pack file is unreadable: ") + path);
    return parse(file.readAll());
}

PackRead PackReader::shipped(const QString &resourcePath)
{
    return load(resourcePath);
}
