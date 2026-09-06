#pragma once

#include <QJsonObject>
#include <QString>
#include <QtGlobal>

/// Brief 15 W4, the recorded half. What this device has been observed to do
/// across a suspend, and the rule that reads it.
///
/// Pure: no file, no platform call, no clock. `SleepProbe` takes the reading
/// and persists it; this decides what a reading means.
struct SleepEvidence {
    /// False is "no reading has been taken on this device", which is a
    /// different thing from "a reading found nothing". Both leave the rungs
    /// off, and they must stay distinguishable: the first can still close, and
    /// a merge has to know which side is empty.
    bool present{false};
    /// The boot session the reading came from. Kept for the record, never for
    /// the decision - see mergeSleepEvidence.
    QString bootId;
    /// The counter that keeps running while the machine sleeps.
    qint64 sleepCountingMs{0};
    /// The counter that stops.
    qint64 workingOnlyMs{0};
    /// sleepCountingMs - workingOnlyMs: accumulated sleep since boot. Stored
    /// rather than re-derived so a record says what it measured even if the
    /// two counters are ever read from somewhere else.
    qint64 divergenceMs{0};
    /// Wall clock at the reading. Evidence with no instant is not evidence.
    qint64 recordedAtMs{0};
};

/// The smallest divergence that counts as an observed sleep: 60 s.
///
/// The two counters are read one line apart, so anything the reading itself can
/// contribute is bounded by the microseconds between the calls - the null this
/// project already recorded read -1 ms. A minute is four orders of magnitude
/// above that, and it is far below any suspend K39 cares about; the jump the
/// rungs exist for is an overnight one. It is a floor rather than a threshold
/// to be tuned: a wrong rung paints a confident chip on the wrong day, so this
/// number moves DOWN only with a reason written beside it.
qint64 sleepDivergenceFloorMs();

/// True when a reading has been taken AND it found this device sleeping for at
/// least the floor. Absent evidence is false, and so is a reading of nought -
/// which is what a machine that has not slept since boot looks like, and is a
/// null rather than a pass.
bool sleepObserved(const SleepEvidence &e);

/// The record that survives, given what is stored and what was just read.
///
/// The larger divergence wins STRICTLY, so a tie keeps the record that is
/// already there. Absent loses to present.
///
/// A tie going to the kept record is what makes `recordedAtMs` mean "when this
/// device was seen to sleep this long" rather than "when the app was last in
/// the foreground". The second would rewrite the file on every resume and would
/// name an instant at which nothing was learnt.
///
/// It keeps the larger reading ACROSS BOOTS on purpose. The question the rungs
/// ask is whether this device's sleep-counting counter really counts sleep,
/// and that is a fact about the machine: once observed it does not un-happen
/// because the machine rebooted. Resetting per boot would throw the answer away
/// every morning and re-open W4 on every restart.
SleepEvidence mergeSleepEvidence(const SleepEvidence &kept,
                                 const SleepEvidence &fresh);

/// The one record key: there is one row, because the fact is about the device.
/// Named here rather than spelled twice - the writer needs it to store and the
/// reader needs it to fetch.
QString sleepEvidenceRowId();

/// The store record. Every key named and typed, matching
/// DeviceSchema::sleepEvidence(). Absent evidence has no record: an empty
/// object, which the store refuses, so a probe cannot write "nothing was read"
/// over a reading that was.
QJsonObject sleepEvidenceRecord(const SleepEvidence &e);

/// The reading back. Absent - never a partial one - on anything that is not a
/// complete, correctly typed record, because a half-read record would be
/// evidence this device never produced.
SleepEvidence sleepEvidenceFromRecord(const QJsonObject &record);
