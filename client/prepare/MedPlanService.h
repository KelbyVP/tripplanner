#pragma once

#include "ITripRepository.h"

#include <QDate>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>

struct MedicationItem {
    QString id;
    QString name;
    QString dose;
    int dailyDoses{1};
    int intervalHours{24};
    bool intervalCritical{false};
    int onHandCount{0};
    int refillLeadDays{7};
    bool refrigerated{false};
    bool sharps{false};
    bool controlledSubstance{false};

    QJsonObject toJson() const;
    static MedicationItem fromJson(const QJsonObject &obj);
};

struct EmergencyCard {
    QString bloodType;
    QString allergies;
    QString conditions;
    QString emergencyContact;
    bool shareWithTripScope{false};

    QJsonObject toJson() const;
    static EmergencyCard fromJson(const QJsonObject &obj);
};

struct MedDosingTransition {
    QString dateIso;
    QString medId;
    QString medName;
    int deltaMinutes{0};
    bool intervalCritical{false};
    bool conflictFlag{false};
    QString scheduleLine;
    QString advisoryLine;
};

class MedPlanService : public QObject
{
    Q_OBJECT

public:
    static constexpr int kDelayMarginDays = 3;

    explicit MedPlanService(QObject *parent = nullptr);
    explicit MedPlanService(const QString &storagePath, QObject *parent = nullptr);

    static QString defaultStoragePath();
    static QString prescriberAdvisory();

    void setStoragePath(const QString &path);
    QString storagePath() const { return m_storagePath; }

    void setReferenceDate(const QDate &date);
    QDate referenceDate() const;

    void setItineraryDays(const QVector<DayRow> &days);
    const QVector<DayRow> &itineraryDays() const { return m_days; }

    QString upsertMedication(const MedicationItem &item);
    QString addMedication(const QString &name,
                          const QString &dose,
                          int dailyDoses,
                          int intervalHours,
                          bool intervalCritical,
                          int onHandCount,
                          int refillLeadDays = 7,
                          bool refrigerated = false,
                          bool sharps = false,
                          bool controlledSubstance = false);
    bool removeMedication(const QString &id);

    QVector<MedicationItem> medications() const { return m_meds; }
    MedicationItem medicationById(const QString &id) const;

    static int requiredSupply(int tripDays, int dailyDoses);
    int requiredSupplyFor(const QString &medId, int tripDays) const;
    int shortfallFor(const QString &medId, int tripDays) const;
    QString refillAlertFor(const QString &medId,
                           int tripDays,
                           const QDate &departureDate = {}) const;

    QStringList checklistLines() const;

    QVector<MedDosingTransition> buildDosingSchedule(const QVector<DayRow> &days) const;
    QVector<MedDosingTransition> buildDosingSchedule() const;

    void setEmergencyCard(const EmergencyCard &card);
    EmergencyCard emergencyCard() const { return m_emergencyCard; }

    bool exportScheduleHtml(const QString &filePath) const;
    bool exportScheduleHtml(const QString &filePath,
                            const QVector<DayRow> &days,
                            int fallbackTripDays = 7) const;

signals:
    void medPlanChanged();

private:
    void loadFromDisk();
    void saveToDisk() const;
    static QString format24HourClock(int minuteOfDay);
    static QString escapeHtml(const QString &raw);

    QString m_storagePath;
    QDate m_referenceDate;
    QVector<DayRow> m_days;
    QVector<MedicationItem> m_meds;
    EmergencyCard m_emergencyCard;
};
