#include "capture/SleepEvidence.h"

#include <QJsonValue>

namespace {

const QString kId = QStringLiteral("id");
const QString kBootId = QStringLiteral("boot_id");
const QString kSleepCounting = QStringLiteral("sleep_counting_ms");
const QString kWorkingOnly = QStringLiteral("working_only_ms");
const QString kDivergence = QStringLiteral("divergence_ms");
const QString kRecordedAt = QStringLiteral("recorded_at_ms");

/// The only row. One device, one answer.
const QString kRowId = QStringLiteral("device");

/// True and fills *out when the key is present and holds a whole number.
/// A key that is absent, or a number written as text, is a refusal rather than
/// a nought - a record that half-reads is evidence this device never produced.
bool wholeAt(const QJsonObject &record, const QString &key, qint64 *out)
{
    const QJsonValue value = record.value(key);
    if (!value.isDouble())
        return false;
    *out = qint64(value.toDouble());
    return true;
}

} // namespace

qint64 sleepDivergenceFloorMs()
{
    return 60'000;
}

bool sleepObserved(const SleepEvidence &e)
{
    return e.present && e.divergenceMs >= sleepDivergenceFloorMs();
}

SleepEvidence mergeSleepEvidence(const SleepEvidence &kept,
                                 const SleepEvidence &fresh)
{
    if (!fresh.present)
        return kept;
    if (!kept.present)
        return fresh;
    return fresh.divergenceMs > kept.divergenceMs ? fresh : kept;
}

QJsonObject sleepEvidenceRecord(const SleepEvidence &e)
{
    if (!e.present)
        return {};
    QJsonObject record;
    record.insert(kId, kRowId);
    record.insert(kBootId, e.bootId);
    record.insert(kSleepCounting, double(e.sleepCountingMs));
    record.insert(kWorkingOnly, double(e.workingOnlyMs));
    record.insert(kDivergence, double(e.divergenceMs));
    record.insert(kRecordedAt, double(e.recordedAtMs));
    return record;
}

SleepEvidence sleepEvidenceFromRecord(const QJsonObject &record)
{
    SleepEvidence e;
    if (!record.value(kId).isString() || !record.value(kBootId).isString())
        return {};
    if (!wholeAt(record, kSleepCounting, &e.sleepCountingMs)
        || !wholeAt(record, kWorkingOnly, &e.workingOnlyMs)
        || !wholeAt(record, kDivergence, &e.divergenceMs)
        || !wholeAt(record, kRecordedAt, &e.recordedAtMs))
        return {};
    e.bootId = record.value(kBootId).toString();
    e.present = true;
    return e;
}

QString sleepEvidenceRowId()
{
    return kRowId;
}
