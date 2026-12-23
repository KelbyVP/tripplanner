#include "prepare/MedPlanService.h"

#include "AppPaths.h"
#include "JsonFileStore.h"
#include "RecordId.h"

#include <QJsonArray>

#include <cmath>

QJsonObject MedicationItem::toJson() const
{
    QJsonObject obj;
    obj.insert(QStringLiteral("id"), id);
    obj.insert(QStringLiteral("name"), name);
    obj.insert(QStringLiteral("dose"), dose);
    obj.insert(QStringLiteral("dailyDoses"), dailyDoses);
    obj.insert(QStringLiteral("intervalHours"), intervalHours);
    obj.insert(QStringLiteral("intervalCritical"), intervalCritical);
    obj.insert(QStringLiteral("onHandCount"), onHandCount);
    obj.insert(QStringLiteral("refillLeadDays"), refillLeadDays);
    obj.insert(QStringLiteral("refrigerated"), refrigerated);
    obj.insert(QStringLiteral("sharps"), sharps);
    obj.insert(QStringLiteral("controlledSubstance"), controlledSubstance);
    return obj;
}

MedicationItem MedicationItem::fromJson(const QJsonObject &obj)
{
    MedicationItem m;
    m.id = obj.value(QStringLiteral("id")).toString().trimmed();
    m.name = obj.value(QStringLiteral("name")).toString().trimmed();
    m.dose = obj.value(QStringLiteral("dose")).toString().trimmed();
    m.dailyDoses = qMax(1, obj.value(QStringLiteral("dailyDoses")).toInt(1));
    m.intervalHours = qBound(1, obj.value(QStringLiteral("intervalHours")).toInt(24), 168);
    m.intervalCritical = obj.value(QStringLiteral("intervalCritical")).toBool(false);
    m.onHandCount = qMax(0, obj.value(QStringLiteral("onHandCount")).toInt(0));
    m.refillLeadDays = qMax(0, obj.value(QStringLiteral("refillLeadDays")).toInt(7));
    m.refrigerated = obj.value(QStringLiteral("refrigerated")).toBool(false);
    m.sharps = obj.value(QStringLiteral("sharps")).toBool(false);
    m.controlledSubstance = obj.value(QStringLiteral("controlledSubstance")).toBool(false);
    return m;
}

QJsonObject EmergencyCard::toJson() const
{
    QJsonObject obj;
    obj.insert(QStringLiteral("bloodType"), bloodType);
    obj.insert(QStringLiteral("allergies"), allergies);
    obj.insert(QStringLiteral("conditions"), conditions);
    obj.insert(QStringLiteral("emergencyContact"), emergencyContact);
    obj.insert(QStringLiteral("shareWithTripScope"), shareWithTripScope);
    return obj;
}

EmergencyCard EmergencyCard::fromJson(const QJsonObject &obj)
{
    EmergencyCard c;
    c.bloodType = obj.value(QStringLiteral("bloodType")).toString().trimmed();
    c.allergies = obj.value(QStringLiteral("allergies")).toString().trimmed();
    c.conditions = obj.value(QStringLiteral("conditions")).toString().trimmed();
    c.emergencyContact = obj.value(QStringLiteral("emergencyContact")).toString().trimmed();
    c.shareWithTripScope = obj.value(QStringLiteral("shareWithTripScope")).toBool(false);
    return c;
}

MedPlanService::MedPlanService(QObject *parent)
    : QObject(parent)
{
}

MedPlanService::MedPlanService(const QString &storagePath, QObject *parent)
    : QObject(parent)
    , m_storagePath(storagePath.trimmed())
{
    if (!m_storagePath.isEmpty())
        loadFromDisk();
}

QString MedPlanService::defaultStoragePath()
{
    return AppPaths::appData() + QStringLiteral("/med_plans.json");
}

QString MedPlanService::prescriberAdvisory()
{
    return QStringLiteral("Confirm any change with your prescriber.");
}

void MedPlanService::setStoragePath(const QString &path)
{
    const QString trimmed = path.trimmed();
    if (m_storagePath == trimmed)
        return;
    m_storagePath = trimmed;
    loadFromDisk();
    emit medPlanChanged();
}

void MedPlanService::setReferenceDate(const QDate &date)
{
    m_referenceDate = date;
}

QDate MedPlanService::referenceDate() const
{
    return m_referenceDate.isValid() ? m_referenceDate : QDate::currentDate();
}

void MedPlanService::setItineraryDays(const QVector<DayRow> &days)
{
    m_days = days;
    emit medPlanChanged();
}

QString MedPlanService::upsertMedication(const MedicationItem &item)
{
    if (item.name.trimmed().isEmpty())
        return {};

    MedicationItem normalized = item;
    if (normalized.id.trimmed().isEmpty())
        normalized.id = newPbRecordId();
    else
        normalized.id = normalized.id.trimmed();
    normalized.name = normalized.name.trimmed();
    normalized.dose = normalized.dose.trimmed();
    normalized.dailyDoses = qMax(1, normalized.dailyDoses);
    normalized.intervalHours = qBound(1, normalized.intervalHours, 168);
    normalized.onHandCount = qMax(0, normalized.onHandCount);
    normalized.refillLeadDays = qMax(0, normalized.refillLeadDays);

    bool found = false;
    for (int i = 0; i < m_meds.size(); ++i) {
        if (m_meds.at(i).id == normalized.id) {
            m_meds[i] = normalized;
            found = true;
            break;
        }
    }
    if (!found)
        m_meds.append(normalized);

    saveToDisk();
    emit medPlanChanged();
    return normalized.id;
}

QString MedPlanService::addMedication(const QString &name,
                                      const QString &dose,
                                      int dailyDoses,
                                      int intervalHours,
                                      bool intervalCritical,
                                      int onHandCount,
                                      int refillLeadDays,
                                      bool refrigerated,
                                      bool sharps,
                                      bool controlledSubstance)
{
    MedicationItem item;
    item.name = name;
    item.dose = dose;
    item.dailyDoses = dailyDoses;
    item.intervalHours = intervalHours;
    item.intervalCritical = intervalCritical;
    item.onHandCount = onHandCount;
    item.refillLeadDays = refillLeadDays;
    item.refrigerated = refrigerated;
    item.sharps = sharps;
    item.controlledSubstance = controlledSubstance;
    return upsertMedication(item);
}

bool MedPlanService::removeMedication(const QString &id)
{
    const QString target = id.trimmed();
    for (int i = 0; i < m_meds.size(); ++i) {
        if (m_meds.at(i).id == target) {
            m_meds.removeAt(i);
            saveToDisk();
            emit medPlanChanged();
            return true;
        }
    }
    return false;
}

MedicationItem MedPlanService::medicationById(const QString &id) const
{
    const QString target = id.trimmed();
    for (const MedicationItem &m : m_meds) {
        if (m.id == target)
            return m;
    }
    return {};
}

int MedPlanService::requiredSupply(int tripDays, int dailyDoses)
{
    return (qMax(0, tripDays) + kDelayMarginDays) * qMax(1, dailyDoses);
}

int MedPlanService::requiredSupplyFor(const QString &medId, int tripDays) const
{
    const MedicationItem med = medicationById(medId);
    if (med.id.isEmpty())
        return 0;
    return requiredSupply(tripDays, med.dailyDoses);
}

int MedPlanService::shortfallFor(const QString &medId, int tripDays) const
{
    const MedicationItem med = medicationById(medId);
    if (med.id.isEmpty())
        return 0;
    const int needed = requiredSupply(tripDays, med.dailyDoses);
    return qMax(0, needed - qMax(0, med.onHandCount));
}

QString MedPlanService::refillAlertFor(const QString &medId,
                                       int tripDays,
                                       const QDate &departureDate) const
{
    const MedicationItem med = medicationById(medId);
    if (med.id.isEmpty())
        return {};
    const int missing = shortfallFor(medId, tripDays);
    if (missing <= 0)
        return {};

    if (!departureDate.isValid()) {
        return QStringLiteral("Short %1 doses - order refill at least %2d before departure.")
            .arg(missing)
            .arg(med.refillLeadDays);
    }

    const QDate orderBy = departureDate.addDays(-med.refillLeadDays);
    const QDate today = referenceDate();
    if (today > orderBy) {
        return QStringLiteral("Short %1 doses - refill lead date %2 passed; contact pharmacy now.")
            .arg(missing)
            .arg(orderBy.toString(Qt::ISODate));
    }
    return QStringLiteral("Short %1 doses - order refill by %2.")
        .arg(missing)
        .arg(orderBy.toString(Qt::ISODate));
}

QStringList MedPlanService::checklistLines() const
{
    QStringList lines;
    if (m_meds.isEmpty())
        return lines;

    lines.append(QStringLiteral("Pack all medications plus 3-day delay margin in carry-on luggage."));

    bool anyRefrigerated = false;
    bool anySharps = false;
    bool anyControlled = false;
    for (const MedicationItem &m : m_meds) {
        anyRefrigerated = anyRefrigerated || m.refrigerated;
        anySharps = anySharps || m.sharps;
        anyControlled = anyControlled || m.controlledSubstance;
    }

    if (anyRefrigerated)
        lines.append(QStringLiteral("Request cabin medical refrigerator and carry insulated cold pack."));
    if (anySharps)
        lines.append(QStringLiteral("Carry travel sharps container and prescriber needle notice."));
    if (anyControlled)
        lines.append(QStringLiteral("Carry signed prescriber customs letter and original pharmacy labels."));

    return lines;
}

QString MedPlanService::format24HourClock(int minuteOfDay)
{
    int wrapped = minuteOfDay % 1440;
    if (wrapped < 0)
        wrapped += 1440;
    const int hh = wrapped / 60;
    const int mm = wrapped % 60;
    return QStringLiteral("%1%2%3")
        .arg(hh, 2, 10, QLatin1Char('0'))
        .arg(QChar(0x003A))
        .arg(mm, 2, 10, QLatin1Char('0'));
}

QVector<MedDosingTransition> MedPlanService::buildDosingSchedule() const
{
    return buildDosingSchedule(m_days);
}

QVector<MedDosingTransition> MedPlanService::buildDosingSchedule(const QVector<DayRow> &days) const
{
    QVector<MedDosingTransition> rows;
    if (m_meds.isEmpty() || days.isEmpty())
        return rows;

    std::optional<int> previousOffset;
    for (int i = 0; i < days.size(); ++i) {
        const DayRow &day = days.at(i);
        int delta = 0;
        if (day.segmentTimeOffsetMin.has_value()) {
            if (previousOffset.has_value())
                delta = day.segmentTimeOffsetMin.value() - previousOffset.value();
            previousOffset = day.segmentTimeOffsetMin;
        }
        if (i > 0 && delta == 0)
            continue;

        const QString dateIso = day.date.isValid()
            ? day.date.toString(Qt::ISODate)
            : QStringLiteral("Day %1").arg(i + 1);

        for (const MedicationItem &med : m_meds) {
            MedDosingTransition tr;
            tr.dateIso = dateIso;
            tr.medId = med.id;
            tr.medName = med.name;
            tr.deltaMinutes = delta;
            tr.intervalCritical = med.intervalCritical;
            tr.conflictFlag = (delta != 0 && med.intervalCritical);

            if (tr.conflictFlag) {
                const QString dir = delta > 0 ? QStringLiteral("+") : QString();
                tr.scheduleLine = QStringLiteral("Clock shift %1%2m conflict - fixed %3h interval")
                    .arg(dir)
                    .arg(delta)
                    .arg(med.intervalHours);
                tr.advisoryLine = prescriberAdvisory();
            } else {
                QStringList doseClocks;
                const int baseStartMin = 480;
                const int stepMin = qMax(60, med.intervalHours * 60);
                const int adjustMin = (delta != 0) ? (delta / 2) : 0;
                for (int d = 0; d < med.dailyDoses; ++d)
                    doseClocks.append(format24HourClock(baseStartMin + d * stepMin + adjustMin));

                if (delta == 0) {
                    tr.scheduleLine = QStringLiteral("Ship clock ") + doseClocks.join(QStringLiteral(", "));
                } else {
                    const QString dir = delta > 0 ? QStringLiteral("+") : QString();
                    tr.scheduleLine = QStringLiteral("Clock shift %1%2m -> ")
                        .arg(dir)
                        .arg(delta)
                        + doseClocks.join(QStringLiteral(", "));
                }
                if (med.intervalCritical)
                    tr.advisoryLine = prescriberAdvisory();
            }
            rows.append(tr);
        }
    }
    return rows;
}

void MedPlanService::setEmergencyCard(const EmergencyCard &card)
{
    m_emergencyCard = card;
    saveToDisk();
    emit medPlanChanged();
}

QString MedPlanService::escapeHtml(const QString &raw)
{
    QString out;
    out.reserve(raw.size());
    for (QChar ch : raw) {
        if (ch == QLatin1Char('&'))
            out += QStringLiteral("&amp;");
        else if (ch == QLatin1Char('<'))
            out += QStringLiteral("&lt;");
        else if (ch == QLatin1Char('>'))
            out += QStringLiteral("&gt;");
        else if (ch == QLatin1Char('"'))
            out += QStringLiteral("&quot;");
        else
            out += ch;
    }
    return out;
}

bool MedPlanService::exportScheduleHtml(const QString &filePath) const
{
    const int tripDays = m_days.isEmpty() ? 7 : m_days.size();
    return exportScheduleHtml(filePath, m_days, tripDays);
}

bool MedPlanService::exportScheduleHtml(const QString &filePath,
                                        const QVector<DayRow> &days,
                                        int fallbackTripDays) const
{
    const QString trimmedPath = filePath.trimmed();
    if (trimmedPath.isEmpty())
        return false;

    const int tripDays = days.isEmpty() ? qMax(1, fallbackTripDays) : days.size();
    QDate departure;
    for (const DayRow &d : days) {
        if (d.date.isValid() && (!departure.isValid() || d.date < departure))
            departure = d.date;
    }

    QString html;
    html += QStringLiteral("<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n<meta charset=\"utf-8\">\n");
    html += QStringLiteral("<title>Medication Schedule and Emergency Card</title>\n");
    html += QStringLiteral("<style>body{font-family:sans-serif;margin:24px;color:#1f2328;}");
    html += QStringLiteral("table{width:100%;border-collapse:collapse;margin-bottom:16px;}");
    html += QStringLiteral("th,td{border:1px solid #ccc;padding:6px 8px;text-align:left;font-size:13px;}");
    html += QStringLiteral(".banner{padding:10px;border:2px solid #8a4b00;background:#fff8eb;font-weight:bold;margin-bottom:16px;}");
    html += QStringLiteral(".card{border:1px solid #444;padding:12px;margin-top:16px;}</style>\n</head>\n<body>\n");
    html += QStringLiteral("<h1>Medication Plan &amp; Emergency Card</h1>\n");
    html += QStringLiteral("<div class=\"banner\">") + escapeHtml(prescriberAdvisory()) + QStringLiteral("</div>\n");

    html += QStringLiteral("<h2>Supply Summary (") + QString::number(tripDays)
        + QStringLiteral(" trip days + 3 delay margin days)</h2>\n");
    html += QStringLiteral("<table><thead><tr><th>Medication</th><th>Dose</th><th>Required</th><th>On Hand</th><th>Shortfall</th><th>Notes</th></tr></thead><tbody>\n");
    for (const MedicationItem &m : m_meds) {
        const int req = requiredSupply(tripDays, m.dailyDoses);
        const int shortCount = qMax(0, req - m.onHandCount);
        const QString alert = refillAlertFor(m.id, tripDays, departure);
        html += QStringLiteral("<tr><td>") + escapeHtml(m.name)
            + QStringLiteral("</td><td>") + escapeHtml(m.dose)
            + QStringLiteral("</td><td>") + QString::number(req)
            + QStringLiteral("</td><td>") + QString::number(m.onHandCount)
            + QStringLiteral("</td><td>") + QString::number(shortCount)
            + QStringLiteral("</td><td>") + escapeHtml(alert.isEmpty() ? (m.intervalCritical ? prescriberAdvisory() : QStringLiteral("OK")) : alert)
            + QStringLiteral("</td></tr>\n");
    }
    html += QStringLiteral("</tbody></table>\n");

    const QVector<MedDosingTransition> transitions = buildDosingSchedule(days);
    if (!transitions.isEmpty()) {
        html += QStringLiteral("<h2>Ship-Clock Dosing Schedule</h2>\n");
        html += QStringLiteral("<table><thead><tr><th>Date</th><th>Medication</th><th>Schedule</th><th>Advisory</th></tr></thead><tbody>\n");
        for (const MedDosingTransition &tr : transitions) {
            html += QStringLiteral("<tr><td>") + escapeHtml(tr.dateIso)
                + QStringLiteral("</td><td>") + escapeHtml(tr.medName)
                + QStringLiteral("</td><td>") + escapeHtml(tr.scheduleLine)
                + QStringLiteral("</td><td>") + escapeHtml(tr.advisoryLine)
                + QStringLiteral("</td></tr>\n");
        }
        html += QStringLiteral("</tbody></table>\n");
    }

    const QStringList checks = checklistLines();
    if (!checks.isEmpty()) {
        html += QStringLiteral("<h2>Travel Checklist</h2>\n<ul>\n");
        for (const QString &line : checks)
            html += QStringLiteral("<li>") + escapeHtml(line) + QStringLiteral("</li>\n");
        html += QStringLiteral("</ul>\n");
    }

    html += QStringLiteral("<div class=\"card\"><h2>Emergency Card</h2>\n");
    html += QStringLiteral("<p><strong>Blood Type</strong> ") + escapeHtml(m_emergencyCard.bloodType) + QStringLiteral("</p>\n");
    html += QStringLiteral("<p><strong>Allergies</strong> ") + escapeHtml(m_emergencyCard.allergies) + QStringLiteral("</p>\n");
    html += QStringLiteral("<p><strong>Conditions</strong> ") + escapeHtml(m_emergencyCard.conditions) + QStringLiteral("</p>\n");
    html += QStringLiteral("<p><strong>Emergency Contact</strong> ") + escapeHtml(m_emergencyCard.emergencyContact) + QStringLiteral("</p>\n");
    html += QStringLiteral("<p><strong>Trip Scope Sharing</strong> ")
        + (m_emergencyCard.shareWithTripScope ? QStringLiteral("Shared with trip companions") : QStringLiteral("Personal device only"))
        + QStringLiteral("</p></div>\n</body>\n</html>\n");

    return JsonFileStore::writeBytes(trimmedPath, html.toUtf8());
}

void MedPlanService::loadFromDisk()
{
    m_meds.clear();
    m_emergencyCard = {};
    if (m_storagePath.isEmpty())
        return;
    QJsonObject root;
    if (!JsonFileStore::read(m_storagePath, &root))
        return;
    const QJsonArray arr = root.value(QStringLiteral("medications")).toArray();
    for (const QJsonValue &val : arr) {
        const MedicationItem item = MedicationItem::fromJson(val.toObject());
        if (!item.id.isEmpty() && !item.name.isEmpty())
            m_meds.append(item);
    }
    if (root.contains(QStringLiteral("emergencyCard")))
        m_emergencyCard = EmergencyCard::fromJson(root.value(QStringLiteral("emergencyCard")).toObject());
}

void MedPlanService::saveToDisk() const
{
    if (m_storagePath.isEmpty())
        return;
    QJsonArray arr;
    for (const MedicationItem &item : m_meds)
        arr.append(item.toJson());
    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("medications"), arr);
    root.insert(QStringLiteral("emergencyCard"), m_emergencyCard.toJson());
    JsonFileStore::write(m_storagePath, root);
}
