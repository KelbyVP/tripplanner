#include "plan/FlightSandboxService.h"

#include "RecordId.h"
#include "plan/PlanTripStore.h"

#include <QJsonArray>
#include <QtMath>
#include <algorithm>

namespace {

QString sandboxFileName()
{
    return QStringLiteral("flight_sandbox.json");
}

QString formatHoursOneDecimal(double hours)
{
    const double rounded = std::round(hours * 10.0) / 10.0;
    if (qFuzzyCompare(rounded + 100.0, std::round(rounded) + 100.0))
        return QString::number(static_cast<int>(std::round(rounded)));
    return QString::number(rounded, 'f', 1);
}

QString formatWholeUsd(double usd)
{
    return QStringLiteral("$%1").arg(qRound(usd));
}

bool isBetterEvaluation(const FlightOptionEvaluation &a, const FlightOptionEvaluation &b)
{
    if (a.riskRank != b.riskRank)
        return a.riskRank < b.riskRank;
    if (!qFuzzyCompare(a.effectiveCostUsd + 1.0, b.effectiveCostUsd + 1.0))
        return a.effectiveCostUsd < b.effectiveCostUsd;
    return a.bufferHours > b.bufferHours;
}

} // namespace

QJsonObject FlightSandboxOption::toJson() const
{
    QJsonObject obj;
    obj.insert(QStringLiteral("id"), id);
    obj.insert(QStringLiteral("label"), label);
    obj.insert(QStringLiteral("airline"), airline);
    obj.insert(QStringLiteral("route"), route);
    obj.insert(QStringLiteral("priceUsd"), priceUsd);
    obj.insert(QStringLiteral("stops"), stops);
    obj.insert(QStringLiteral("shortestLayoverMin"), shortestLayoverMin);
    obj.insert(QStringLiteral("arrivalDaysBeforeEmbark"), arrivalDaysBeforeEmbark);
    obj.insert(QStringLiteral("arrivalHour"), arrivalHour);
    obj.insert(QStringLiteral("allAboardHour"), allAboardHour);
    obj.insert(QStringLiteral("hotelCostUsd"), hotelCostUsd);
    obj.insert(QStringLiteral("isDisembarkReturn"), isDisembarkReturn);
    obj.insert(QStringLiteral("departureHour"), departureHour);
    obj.insert(QStringLiteral("gangwayOpenHour"), gangwayOpenHour);
    return obj;
}

FlightSandboxOption FlightSandboxOption::fromJson(const QJsonObject &obj)
{
    FlightSandboxOption opt;
    opt.id = obj.value(QStringLiteral("id")).toString().trimmed();
    opt.label = obj.value(QStringLiteral("label")).toString().trimmed();
    opt.airline = obj.value(QStringLiteral("airline")).toString().trimmed();
    opt.route = obj.value(QStringLiteral("route")).toString().trimmed();
    opt.priceUsd = std::max(0.0, obj.value(QStringLiteral("priceUsd")).toDouble(0.0));
    opt.stops = std::max(0, obj.value(QStringLiteral("stops")).toInt(0));
    opt.shortestLayoverMin = std::max(0, obj.value(QStringLiteral("shortestLayoverMin")).toInt(0));
    opt.arrivalDaysBeforeEmbark =
        std::clamp(obj.value(QStringLiteral("arrivalDaysBeforeEmbark")).toInt(0), 0, 7);
    opt.arrivalHour = std::clamp(obj.value(QStringLiteral("arrivalHour")).toDouble(12.0), 0.0, 24.0);
    opt.allAboardHour =
        std::clamp(obj.value(QStringLiteral("allAboardHour")).toDouble(16.0), 0.0, 24.0);
    opt.hotelCostUsd = std::max(0.0, obj.value(QStringLiteral("hotelCostUsd")).toDouble(0.0));
    opt.isDisembarkReturn = obj.value(QStringLiteral("isDisembarkReturn")).toBool(false);
    opt.departureHour =
        std::clamp(obj.value(QStringLiteral("departureHour")).toDouble(13.0), 0.0, 24.0);
    opt.gangwayOpenHour =
        std::clamp(obj.value(QStringLiteral("gangwayOpenHour")).toDouble(7.0), 0.0, 24.0);
    return opt;
}

void FlightSandboxService::setStorageDir(const QString &storageDir)
{
    m_storageDir = storageDir.trimmed();
}

FlightOptionEvaluation FlightSandboxService::evaluate(const FlightSandboxOption &raw)
{
    FlightSandboxOption opt = raw;
    opt.priceUsd = std::max(0.0, opt.priceUsd);
    opt.hotelCostUsd = std::max(0.0, opt.hotelCostUsd);
    opt.stops = std::max(0, opt.stops);
    opt.shortestLayoverMin = std::max(0, opt.shortestLayoverMin);
    opt.arrivalDaysBeforeEmbark = std::clamp(opt.arrivalDaysBeforeEmbark, 0, 7);

    FlightOptionEvaluation eval;
    eval.option = opt;
    eval.effectiveCostUsd =
        opt.priceUsd + static_cast<double>(opt.arrivalDaysBeforeEmbark) * opt.hotelCostUsd;
    eval.tightConnection = (opt.stops > 0 && opt.shortestLayoverMin < 75);

    if (opt.isDisembarkReturn) {
        const double readyAtAirportHour = opt.gangwayOpenHour + 3.0;
        eval.bufferHours = opt.departureHour - readyAtAirportHour;
        if (eval.bufferHours < 0.5 || (eval.bufferHours < 1.5 && eval.tightConnection)) {
            eval.riskRank = 2;
            eval.riskLevel = QStringLiteral("High missed-ship risk");
        } else if (eval.bufferHours < 2.0 || eval.tightConnection) {
            eval.riskRank = 1;
            eval.riskLevel = QStringLiteral("Moderate risk");
        } else {
            eval.riskRank = 0;
            eval.riskLevel = QStringLiteral("Low risk");
        }
        eval.riskDetailLine =
            QStringLiteral("%1h airport margin after gangway + 3h customs/transfer")
                .arg(formatHoursOneDecimal(eval.bufferHours));
    } else {
        eval.bufferHours =
            static_cast<double>(opt.arrivalDaysBeforeEmbark) * 24.0
            + (opt.allAboardHour - opt.arrivalHour);
        if (eval.bufferHours < 4.0
            || (opt.arrivalDaysBeforeEmbark == 0 && eval.tightConnection)
            || (opt.arrivalDaysBeforeEmbark == 0 && opt.stops >= 2)) {
            eval.riskRank = 2;
            eval.riskLevel = QStringLiteral("High missed-ship risk");
        } else if (opt.arrivalDaysBeforeEmbark == 0
                   || eval.tightConnection
                   || eval.bufferHours < 10.0) {
            eval.riskRank = 1;
            eval.riskLevel = QStringLiteral("Moderate risk");
        } else {
            eval.riskRank = 0;
            eval.riskLevel = QStringLiteral("Low risk");
        }
        eval.riskDetailLine = QStringLiteral("%1h buffer before all-aboard")
                                  .arg(formatHoursOneDecimal(eval.bufferHours));
    }

    if (eval.tightConnection) {
        eval.riskDetailLine +=
            QStringLiteral(" · tight %1m layover (< 75m)").arg(opt.shortestLayoverMin);
    } else if (opt.stops == 0) {
        eval.riskDetailLine += QStringLiteral(" · nonstop");
    } else {
        eval.riskDetailLine +=
            QStringLiteral(" · %1 stop(s), %2m layover").arg(opt.stops).arg(opt.shortestLayoverMin);
    }

    return eval;
}

QString FlightSandboxService::saveOption(const QString &tripId, const FlightSandboxOption &input)
{
    if (tripId.trimmed().isEmpty() || input.label.trimmed().isEmpty() || m_storageDir.isEmpty())
        return {};

    FlightSandboxOption clean = FlightSandboxOption::fromJson(input.toJson());
    clean.id = input.id.trimmed().isEmpty() ? newPbRecordId() : input.id.trimmed();
    clean.label = input.label.trimmed();

    const QJsonArray existingArr = PlanTripStore::readTripArray(m_storageDir, sandboxFileName(), tripId);
    QJsonArray updated;
    bool replaced = false;
    for (const QJsonValue &val : existingArr) {
        const FlightSandboxOption existing = FlightSandboxOption::fromJson(val.toObject());
        if (existing.id == clean.id) {
            updated.append(clean.toJson());
            replaced = true;
        } else if (!existing.label.isEmpty()) {
            updated.append(val);
        }
    }
    if (!replaced)
        updated.append(clean.toJson());
    return PlanTripStore::writeTripArray(m_storageDir, sandboxFileName(), tripId, updated)
        ? clean.id
        : QString();
}

bool FlightSandboxService::removeOption(const QString &tripId, const QString &id)
{
    const QString target = id.trimmed();
    if (tripId.trimmed().isEmpty() || target.isEmpty() || m_storageDir.isEmpty())
        return false;
    const QJsonArray arr = PlanTripStore::readTripArray(m_storageDir, sandboxFileName(), tripId);
    QJsonArray kept;
    bool removed = false;
    for (const QJsonValue &val : arr) {
        if (val.toObject().value(QStringLiteral("id")).toString().trimmed() == target)
            removed = true;
        else
            kept.append(val);
    }
    if (!removed)
        return false;
    return PlanTripStore::writeTripArray(m_storageDir, sandboxFileName(), tripId, kept);
}

QVector<FlightSandboxOption> FlightSandboxService::options(const QString &tripId) const
{
    QVector<FlightSandboxOption> out;
    const QJsonArray arr = PlanTripStore::readTripArray(m_storageDir, sandboxFileName(), tripId);
    out.reserve(arr.size());
    for (const QJsonValue &val : arr) {
        const FlightSandboxOption opt = FlightSandboxOption::fromJson(val.toObject());
        if (!opt.id.isEmpty() && !opt.label.isEmpty())
            out.append(opt);
    }
    return out;
}

QVector<FlightOptionEvaluation> FlightSandboxService::evaluatedOptions(const QString &tripId) const
{
    const QVector<FlightSandboxOption> raw = options(tripId);
    QVector<FlightOptionEvaluation> out;
    out.reserve(raw.size());
    for (const FlightSandboxOption &opt : raw)
        out.append(evaluate(opt));
    return out;
}

QString FlightSandboxService::bestOptionSummaryLine(const QString &tripId) const
{
    const QVector<FlightOptionEvaluation> evals = evaluatedOptions(tripId);
    if (evals.isEmpty()) {
        return QStringLiteral(
            "Add flight options to compare total airfare plus hotel cost and missed-ship risk.");
    }
    if (evals.size() == 1) {
        const FlightOptionEvaluation &only = evals.first();
        return QStringLiteral("%1 costs %2 effective (%3, %4h buffer).")
            .arg(only.option.label,
                 formatWholeUsd(only.effectiveCostUsd),
                 only.riskLevel,
                 formatHoursOneDecimal(only.bufferHours));
    }

    QVector<FlightOptionEvaluation> sorted = evals;
    std::sort(sorted.begin(), sorted.end(), isBetterEvaluation);
    const FlightOptionEvaluation &best = sorted.first();

    const FlightOptionEvaluation *bestDayEarly = nullptr;
    const FlightOptionEvaluation *bestSameDay = nullptr;
    for (const FlightOptionEvaluation &e : sorted) {
        if (e.option.isDisembarkReturn)
            continue;
        if (e.option.arrivalDaysBeforeEmbark >= 1 && !bestDayEarly)
            bestDayEarly = &e;
        if (e.option.arrivalDaysBeforeEmbark == 0 && !bestSameDay)
            bestSameDay = &e;
    }

    if (bestDayEarly && bestSameDay) {
        const int deltaUsd = qRound(bestDayEarly->effectiveCostUsd - bestSameDay->effectiveCostUsd);
        if (deltaUsd <= 0) {
            return QStringLiteral(
                       "Recommended — %1 (%2 total with hotel, %3) saves %4 over same-day %5 and "
                       "gives %6h buffer before all-aboard.")
                .arg(bestDayEarly->option.label,
                     formatWholeUsd(bestDayEarly->effectiveCostUsd),
                     bestDayEarly->riskLevel,
                     formatWholeUsd(std::abs(deltaUsd)),
                     bestSameDay->option.label,
                     formatHoursOneDecimal(bestDayEarly->bufferHours));
        }
        return QStringLiteral(
                   "Recommended — %1 (%2 total with hotel, %3) adds %4 over same-day %5 (%6, %7) "
                   "to buy %8h buffer before all-aboard.")
            .arg(bestDayEarly->option.label,
                 formatWholeUsd(bestDayEarly->effectiveCostUsd),
                 bestDayEarly->riskLevel,
                 formatWholeUsd(deltaUsd),
                 bestSameDay->option.label,
                 formatWholeUsd(bestSameDay->effectiveCostUsd),
                 bestSameDay->riskLevel,
                 formatHoursOneDecimal(bestDayEarly->bufferHours));
    }

    return QStringLiteral("Recommended — %1 (%2 effective, %3, %4h buffer).")
        .arg(best.option.label,
             formatWholeUsd(best.effectiveCostUsd),
             best.riskLevel,
             formatHoursOneDecimal(best.bufferHours));
}
