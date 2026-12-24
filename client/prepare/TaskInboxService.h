#pragma once

#include <QDate>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QVector>

struct PrepareTaskItem {
    QString id;
    QString title;
    QString traveler;
    QString tripId;
    QString actByIso;
    QString urgency{QStringLiteral("calm")};
    bool standingWatch{false};
    QString status{QStringLiteral("open")};
    QString dismissReason;
    QString confirmedIso;
    double windowRatio{1.0};

    QJsonObject toJson() const;
    static PrepareTaskItem fromJson(const QJsonObject &obj);
};

class TaskInboxService : public QObject
{
    Q_OBJECT

public:
    explicit TaskInboxService(QObject *parent = nullptr);
    explicit TaskInboxService(const QString &storagePath, QObject *parent = nullptr);

    static QString defaultStoragePath();

    void setStoragePath(const QString &path);
    QString storagePath() const { return m_storagePath; }

    void setReferenceDate(const QDate &date);
    QDate referenceDate() const;

    void setActiveFilter(const QString &filter);
    QString activeFilter() const { return m_activeFilter; }

    void setActiveTraveler(const QString &traveler);
    QString activeTraveler() const { return m_activeTraveler; }

    void setActiveTripId(const QString &tripId);
    QString activeTripId() const { return m_activeTripId; }

    QString addTask(const QString &title,
                    const QString &traveler = {},
                    const QString &actByIso = {},
                    const QString &urgency = {},
                    bool standingWatch = false,
                    const QString &tripId = {});

    void upsertStandingWatch(const QString &watchId,
                             const QString &title,
                             const QString &traveler,
                             const QString &actByIso);
    void removeStandingWatchesWithPrefix(const QString &idPrefix);

    bool completeTask(const QString &id, const QDate &onDate = {});
    bool snoozeTask(const QString &id);
    bool dismissTask(const QString &id, const QString &reason);
    bool removeTask(const QString &id);

    QVector<PrepareTaskItem> tasks() const { return m_tasks; }
    QVector<PrepareTaskItem> filteredTasks() const;
    QVector<PrepareTaskItem> filteredTasks(const QString &filter) const;
    PrepareTaskItem taskById(const QString &id) const;

    int openCount() const;
    int resolvedCount() const;
    double drainingProgressRatio() const;
    double completionRatio() const;

    static QString computeUrgency(const QDate &today, const QDate &actBy);
    static double computeWindowRatio(const QDate &today, const QDate &actBy);

signals:
    void tasksChanged();

private:
    void loadFromDisk();
    void saveToDisk() const;
    void refreshDerivedFields();
    int indexOfId(const QString &id) const;
    static int urgencyRank(const QString &urgency);
    static bool isKnownUrgency(const QString &urgency);

    QString m_storagePath;
    QDate m_referenceDate;
    QString m_activeFilter{QStringLiteral("all")};
    QString m_activeTraveler;
    QString m_activeTripId;
    QVector<PrepareTaskItem> m_tasks;
};
