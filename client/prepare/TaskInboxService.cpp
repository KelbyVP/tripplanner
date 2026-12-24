#include "prepare/TaskInboxService.h"

#include "AppPaths.h"
#include "JsonFileStore.h"
#include "RecordId.h"

#include <QJsonArray>

#include <algorithm>

QJsonObject PrepareTaskItem::toJson() const
{
    QJsonObject obj;
    obj.insert(QStringLiteral("id"), id);
    obj.insert(QStringLiteral("title"), title);
    obj.insert(QStringLiteral("traveler"), traveler);
    obj.insert(QStringLiteral("tripId"), tripId);
    obj.insert(QStringLiteral("actByIso"), actByIso);
    obj.insert(QStringLiteral("urgency"), urgency);
    obj.insert(QStringLiteral("standingWatch"), standingWatch);
    obj.insert(QStringLiteral("status"), status);
    obj.insert(QStringLiteral("dismissReason"), dismissReason);
    obj.insert(QStringLiteral("confirmedIso"), confirmedIso);
    obj.insert(QStringLiteral("windowRatio"), windowRatio);
    return obj;
}

PrepareTaskItem PrepareTaskItem::fromJson(const QJsonObject &obj)
{
    PrepareTaskItem item;
    item.id = obj.value(QStringLiteral("id")).toString().trimmed();
    item.title = obj.value(QStringLiteral("title")).toString().trimmed();
    item.traveler = obj.value(QStringLiteral("traveler")).toString().trimmed();
    item.tripId = obj.value(QStringLiteral("tripId")).toString().trimmed();
    item.actByIso = obj.value(QStringLiteral("actByIso")).toString().trimmed();
    item.urgency = obj.value(QStringLiteral("urgency")).toString(QStringLiteral("calm"));
    item.standingWatch = obj.value(QStringLiteral("standingWatch")).toBool(false);
    item.status = obj.value(QStringLiteral("status")).toString(QStringLiteral("open"));
    item.dismissReason = obj.value(QStringLiteral("dismissReason")).toString();
    item.confirmedIso = obj.value(QStringLiteral("confirmedIso")).toString().trimmed();
    item.windowRatio = obj.value(QStringLiteral("windowRatio")).toDouble(1.0);
    return item;
}

TaskInboxService::TaskInboxService(QObject *parent)
    : QObject(parent)
{
}

TaskInboxService::TaskInboxService(const QString &storagePath, QObject *parent)
    : QObject(parent)
    , m_storagePath(storagePath.trimmed())
{
    if (!m_storagePath.isEmpty())
        loadFromDisk();
}

QString TaskInboxService::defaultStoragePath()
{
    return AppPaths::appData() + QStringLiteral("/prepare_tasks.json");
}

void TaskInboxService::setStoragePath(const QString &path)
{
    const QString trimmed = path.trimmed();
    if (m_storagePath == trimmed)
        return;
    m_storagePath = trimmed;
    loadFromDisk();
    emit tasksChanged();
}

void TaskInboxService::setReferenceDate(const QDate &date)
{
    if (m_referenceDate == date)
        return;
    m_referenceDate = date;
    refreshDerivedFields();
    emit tasksChanged();
}

QDate TaskInboxService::referenceDate() const
{
    return m_referenceDate.isValid() ? m_referenceDate : QDate::currentDate();
}

void TaskInboxService::setActiveFilter(const QString &filter)
{
    const QString cleaned = filter.trimmed().toLower();
    const QString chosen = (cleaned == QLatin1String("mine")
                            || cleaned == QLatin1String("trip")
                            || cleaned == QLatin1String("watches")
                            || cleaned == QLatin1String("confirmed"))
        ? cleaned
        : QStringLiteral("all");
    if (m_activeFilter == chosen)
        return;
    m_activeFilter = chosen;
    emit tasksChanged();
}

void TaskInboxService::setActiveTraveler(const QString &traveler)
{
    const QString trimmed = traveler.trimmed();
    if (m_activeTraveler == trimmed)
        return;
    m_activeTraveler = trimmed;
    emit tasksChanged();
}

void TaskInboxService::setActiveTripId(const QString &tripId)
{
    const QString trimmed = tripId.trimmed();
    if (m_activeTripId == trimmed)
        return;
    m_activeTripId = trimmed;
    emit tasksChanged();
}

bool TaskInboxService::isKnownUrgency(const QString &urgency)
{
    return urgency == QLatin1String("calm")
        || urgency == QLatin1String("upcoming")
        || urgency == QLatin1String("urgent")
        || urgency == QLatin1String("overdue");
}

int TaskInboxService::urgencyRank(const QString &urgency)
{
    if (urgency == QLatin1String("overdue"))
        return 0;
    if (urgency == QLatin1String("urgent"))
        return 1;
    if (urgency == QLatin1String("upcoming"))
        return 2;
    return 3;
}

QString TaskInboxService::computeUrgency(const QDate &today, const QDate &actBy)
{
    if (!today.isValid() || !actBy.isValid())
        return QStringLiteral("calm");
    const qint64 daysLeft = today.daysTo(actBy);
    if (daysLeft < 0)
        return QStringLiteral("overdue");
    if (daysLeft <= 7)
        return QStringLiteral("urgent");
    if (daysLeft <= 30)
        return QStringLiteral("upcoming");
    return QStringLiteral("calm");
}

double TaskInboxService::computeWindowRatio(const QDate &today, const QDate &actBy)
{
    if (!today.isValid() || !actBy.isValid())
        return 1.0;
    const qint64 daysLeft = today.daysTo(actBy);
    if (daysLeft <= 0)
        return 0.0;
    if (daysLeft >= 30)
        return 1.0;
    return qBound(0.0, static_cast<double>(daysLeft) / 30.0, 1.0);
}

QString TaskInboxService::addTask(const QString &title,
                                  const QString &traveler,
                                  const QString &actByIso,
                                  const QString &urgency,
                                  bool standingWatch,
                                  const QString &tripId)
{
    const QString cleanedTitle = title.trimmed();
    if (cleanedTitle.isEmpty())
        return {};

    PrepareTaskItem item;
    item.id = newPbRecordId();
    item.title = cleanedTitle;
    item.traveler = traveler.trimmed();
    item.tripId = tripId.trimmed();
    item.standingWatch = standingWatch;
    item.status = QStringLiteral("open");

    const QDate parsedActBy = actByIso.trimmed().isEmpty()
        ? QDate()
        : QDate::fromString(actByIso.trimmed().left(10), Qt::ISODate);
    if (parsedActBy.isValid())
        item.actByIso = parsedActBy.toString(Qt::ISODate);

    const QString cleanedUrgency = urgency.trimmed().toLower();
    if (isKnownUrgency(cleanedUrgency)) {
        item.urgency = cleanedUrgency;
    } else {
        item.urgency = computeUrgency(referenceDate(), parsedActBy);
    }
    item.windowRatio = computeWindowRatio(referenceDate(), parsedActBy);

    m_tasks.append(item);
    saveToDisk();
    emit tasksChanged();
    return item.id;
}

void TaskInboxService::upsertStandingWatch(const QString &watchId,
                                           const QString &title,
                                           const QString &traveler,
                                           const QString &actByIso)
{
    const QString id = watchId.trimmed();
    const QString cleanedTitle = title.trimmed();
    if (id.isEmpty() || cleanedTitle.isEmpty())
        return;

    const QDate parsedActBy = QDate::fromString(actByIso.trimmed().left(10), Qt::ISODate);
    const QString normalizedActBy = parsedActBy.isValid() ? parsedActBy.toString(Qt::ISODate) : QString();
    const QString urg = computeUrgency(referenceDate(), parsedActBy);
    const double ratio = computeWindowRatio(referenceDate(), parsedActBy);

    const int existing = indexOfId(id);
    if (existing >= 0) {
        PrepareTaskItem &cur = m_tasks[existing];
        const bool dateMoved = (cur.actByIso != normalizedActBy);
        cur.title = cleanedTitle;
        cur.traveler = traveler.trimmed();
        cur.actByIso = normalizedActBy;
        cur.urgency = urg;
        cur.windowRatio = ratio;
        cur.standingWatch = true;
        if (dateMoved && (cur.status == QLatin1String("done") || cur.status == QLatin1String("dismissed"))) {
            cur.status = QStringLiteral("open");
            cur.confirmedIso.clear();
            cur.dismissReason.clear();
        }
    } else {
        PrepareTaskItem item;
        item.id = id;
        item.title = cleanedTitle;
        item.traveler = traveler.trimmed();
        item.actByIso = normalizedActBy;
        item.urgency = urg;
        item.standingWatch = true;
        item.status = QStringLiteral("open");
        item.windowRatio = ratio;
        m_tasks.append(item);
    }

    saveToDisk();
    emit tasksChanged();
}

void TaskInboxService::removeStandingWatchesWithPrefix(const QString &idPrefix)
{
    if (idPrefix.isEmpty())
        return;
    const auto before = m_tasks.size();
    m_tasks.erase(std::remove_if(m_tasks.begin(), m_tasks.end(),
                                 [&idPrefix](const PrepareTaskItem &t) {
                                     return t.standingWatch && t.id.startsWith(idPrefix);
                                 }),
                  m_tasks.end());
    if (m_tasks.size() != before) {
        saveToDisk();
        emit tasksChanged();
    }
}

bool TaskInboxService::completeTask(const QString &id, const QDate &onDate)
{
    const int idx = indexOfId(id.trimmed());
    if (idx < 0)
        return false;
    const QDate stamp = onDate.isValid() ? onDate : referenceDate();
    m_tasks[idx].status = QStringLiteral("done");
    m_tasks[idx].confirmedIso = stamp.toString(Qt::ISODate);
    m_tasks[idx].windowRatio = 0.0;
    saveToDisk();
    emit tasksChanged();
    return true;
}

bool TaskInboxService::snoozeTask(const QString &id)
{
    const int idx = indexOfId(id.trimmed());
    if (idx < 0)
        return false;
    PrepareTaskItem &item = m_tasks[idx];
    const QDate base = item.actByIso.isEmpty()
        ? referenceDate()
        : QDate::fromString(item.actByIso.left(10), Qt::ISODate);
    const QDate nextDate = (base.isValid() ? base : referenceDate()).addDays(3);
    item.actByIso = nextDate.toString(Qt::ISODate);
    item.status = QStringLiteral("snoozed");
    item.urgency = computeUrgency(referenceDate(), nextDate);
    item.windowRatio = computeWindowRatio(referenceDate(), nextDate);
    saveToDisk();
    emit tasksChanged();
    return true;
}

bool TaskInboxService::dismissTask(const QString &id, const QString &reason)
{
    const QString cleanedReason = reason.trimmed();
    if (cleanedReason.isEmpty())
        return false;
    const int idx = indexOfId(id.trimmed());
    if (idx < 0)
        return false;
    PrepareTaskItem &item = m_tasks[idx];
    item.status = QStringLiteral("dismissed");
    item.dismissReason = cleanedReason;
    item.confirmedIso = referenceDate().toString(Qt::ISODate);
    item.windowRatio = 0.0;
    saveToDisk();
    emit tasksChanged();
    return true;
}

bool TaskInboxService::removeTask(const QString &id)
{
    const int idx = indexOfId(id.trimmed());
    if (idx < 0)
        return false;
    m_tasks.removeAt(idx);
    saveToDisk();
    emit tasksChanged();
    return true;
}

QVector<PrepareTaskItem> TaskInboxService::filteredTasks() const
{
    return filteredTasks(m_activeFilter);
}

QVector<PrepareTaskItem> TaskInboxService::filteredTasks(const QString &filter) const
{
    const QString f = filter.trimmed().toLower();
    QVector<PrepareTaskItem> out;
    for (const PrepareTaskItem &item : m_tasks) {
        const bool isConfirmed = (item.status == QLatin1String("done")
                                  || item.status == QLatin1String("dismissed"));
        if (f == QLatin1String("confirmed")) {
            if (isConfirmed)
                out.append(item);
            continue;
        }
        if (isConfirmed)
            continue;

        if (f == QLatin1String("watches")) {
            if (item.standingWatch)
                out.append(item);
        } else if (f == QLatin1String("trip")) {
            if (!item.tripId.isEmpty()
                && (m_activeTripId.isEmpty() || item.tripId == m_activeTripId)) {
                out.append(item);
            }
        } else if (f == QLatin1String("mine")) {
            if (item.traveler.isEmpty()
                || m_activeTraveler.isEmpty()
                || item.traveler.compare(m_activeTraveler, Qt::CaseInsensitive) == 0) {
                out.append(item);
            }
        } else {
            out.append(item);
        }
    }

    std::sort(out.begin(), out.end(), [](const PrepareTaskItem &a, const PrepareTaskItem &b) {
        const int ra = urgencyRank(a.urgency);
        const int rb = urgencyRank(b.urgency);
        if (ra != rb)
            return ra < rb;
        if (a.actByIso != b.actByIso) {
            if (a.actByIso.isEmpty())
                return false;
            if (b.actByIso.isEmpty())
                return true;
            return a.actByIso < b.actByIso;
        }
        if (a.traveler != b.traveler)
            return a.traveler < b.traveler;
        return a.id < b.id;
    });
    return out;
}

PrepareTaskItem TaskInboxService::taskById(const QString &id) const
{
    const int idx = indexOfId(id.trimmed());
    return idx >= 0 ? m_tasks.at(idx) : PrepareTaskItem{};
}

int TaskInboxService::openCount() const
{
    int count = 0;
    for (const PrepareTaskItem &item : m_tasks) {
        if (item.status == QLatin1String("open") || item.status == QLatin1String("snoozed"))
            ++count;
    }
    return count;
}

int TaskInboxService::resolvedCount() const
{
    int count = 0;
    for (const PrepareTaskItem &item : m_tasks) {
        if (item.status == QLatin1String("done") || item.status == QLatin1String("dismissed"))
            ++count;
    }
    return count;
}

double TaskInboxService::drainingProgressRatio() const
{
    if (m_tasks.isEmpty())
        return 0.0;
    return qBound(0.0, static_cast<double>(openCount()) / static_cast<double>(m_tasks.size()), 1.0);
}

double TaskInboxService::completionRatio() const
{
    if (m_tasks.isEmpty())
        return 1.0;
    return qBound(0.0, static_cast<double>(resolvedCount()) / static_cast<double>(m_tasks.size()), 1.0);
}

int TaskInboxService::indexOfId(const QString &id) const
{
    for (int i = 0; i < m_tasks.size(); ++i) {
        if (m_tasks.at(i).id == id)
            return i;
    }
    return -1;
}

void TaskInboxService::refreshDerivedFields()
{
    const QDate today = referenceDate();
    for (PrepareTaskItem &item : m_tasks) {
        if (item.status == QLatin1String("done") || item.status == QLatin1String("dismissed")) {
            item.windowRatio = 0.0;
            continue;
        }
        const QDate actBy = item.actByIso.isEmpty()
            ? QDate()
            : QDate::fromString(item.actByIso.left(10), Qt::ISODate);
        if (actBy.isValid()) {
            item.urgency = computeUrgency(today, actBy);
            item.windowRatio = computeWindowRatio(today, actBy);
        }
    }
}

void TaskInboxService::loadFromDisk()
{
    m_tasks.clear();
    if (m_storagePath.isEmpty())
        return;
    QJsonObject root;
    if (!JsonFileStore::read(m_storagePath, &root))
        return;
    const QJsonArray arr = root.value(QStringLiteral("tasks")).toArray();
    for (const QJsonValue &val : arr) {
        const PrepareTaskItem item = PrepareTaskItem::fromJson(val.toObject());
        if (!item.id.isEmpty() && !item.title.isEmpty())
            m_tasks.append(item);
    }
    refreshDerivedFields();
}

void TaskInboxService::saveToDisk() const
{
    if (m_storagePath.isEmpty())
        return;
    QJsonArray arr;
    for (const PrepareTaskItem &item : m_tasks)
        arr.append(item.toJson());
    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("tasks"), arr);
    JsonFileStore::write(m_storagePath, root);
}
