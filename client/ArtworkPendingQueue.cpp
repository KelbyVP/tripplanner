#include "ArtworkPendingQueue.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>

namespace {

QString pendingPath(const QString &root)
{
    return QDir(root).filePath(QStringLiteral("pending.json"));
}

} // namespace

ArtworkPendingQueue::ArtworkPendingQueue(QString root)
    : m_root(std::move(root))
{
}

void ArtworkPendingQueue::enqueue(const QJsonObject &request)
{
    const QString key = request.value(QStringLiteral("subject_key")).toString();
    if (key.isEmpty())
        return;
    if (!QDir(m_root).exists() && !QDir().mkpath(m_root))
        return;
    QJsonArray list = requests();
    for (const QJsonValue &value : list) {
        if (value.toObject().value(QStringLiteral("subject_key")).toString() == key)
            return;
    }
    list.append(request);
    save(list);
}

QJsonArray ArtworkPendingQueue::requests() const
{
    QFile f(pendingPath(m_root));
    if (!f.open(QIODevice::ReadOnly))
        return {};
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject())
        return {};
    return doc.object().value(QStringLiteral("requests")).toArray();
}

void ArtworkPendingQueue::save(const QJsonArray &requests)
{
    if (!QDir(m_root).exists() && !QDir().mkpath(m_root))
        return;
    QJsonObject obj;
    obj.insert(QStringLiteral("requests"), requests);
    QFile f(pendingPath(m_root));
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return;
    f.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
}
