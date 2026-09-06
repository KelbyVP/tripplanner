// The look-lock plates under client/docs/look-lock/ are captured by hand from a
// real window. Nothing in the build produces them, so nothing in the build knew
// when they stopped telling the truth: the walk pipeline moved the Halifax
// fixture from 18 to 17 minutes and six PNGs went on painting "18 min walk +
// buffer" for weeks, silently.
//
// This is the seam that was missing. leaveby-fixture.json sits beside the
// plates and records the leave-by day row of the fixture as it stood when the
// PNGs were taken. capture-look-lock.ps1 reads those values out of the fixture
// FILE, not off the window - the only thing it asserts about actual pixels is
// the skin ground - so what the record pins is the DATA VERSION the plates were
// captured beside. Change travelMeta and this test fails, naming the key, the
// recorded value and the live one, so the fixture edit and the re-capture land
// together or not at all.
//
// The record equals what the plates PAINTED only while look-lock keeps binding
// each of these keys from the fixture, and that is a second, independent thing
// to be wrong about: a one-line regression in applyLookLock would paint the
// engine's string while this file went on agreeing with the fixture, and the
// gate would stay green through exactly the plate-vs-record divergence it was
// built to close. So the binding half is gated too, below, by driving
// LeaveByViewModel under look-lock and reading the painted properties back.
//
// It deliberately does NOT compare pixels. A pixel gate would fail on a font
// hint or a driver change and teach everyone to ignore it.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QRegularExpression>
#include <QSet>
#include <QByteArray>
#include <QChar>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QStringList>

#include "FixtureRepository.h"
#include "FixtureTrip.h"
#include "LeaveByViewModel.h"
#include "SkinController.h"

namespace {

QString clientRoot()
{
    return QStringLiteral(TP_CLIENT_ROOT);
}

QString lookLockDir()
{
    return QDir(clientRoot()).filePath(QStringLiteral("docs/look-lock"));
}

QString fingerprintPath()
{
    return QDir(lookLockDir()).filePath(QStringLiteral("leaveby-fixture.json"));
}

QByteArray readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return QByteArray();
    return file.readAll();
}

QJsonObject readObject(const QString &path)
{
    return QJsonDocument::fromJson(readFile(path)).object();
}

/// The leave-by day the capture painted: the fixture's own live day, resolved
/// the way FixtureTrip::indexOfLiveDate resolves it, so the guard follows the
/// app instead of hard-coding a date the fixture could move.
QJsonObject liveDay(const QJsonObject &trip)
{
    const QString liveDate = trip.value(QStringLiteral("liveDate")).toString();
    const QJsonArray days = trip.value(QStringLiteral("days")).toArray();
    for (const QJsonValue &value : days) {
        const QJsonObject day = value.toObject();
        if (day.value(QStringLiteral("date")).toString() == liveDate)
            return day;
    }
    return QJsonObject();
}

/// Every string the leave-by screen paints out of the day row, and therefore
/// every string a plate can go stale on. Declared here rather than read off the
/// fingerprint file: a key added here fails until the fingerprint records it,
/// and a key the fingerprint invents fails as unknown. Neither side can drift
/// alone.
QStringList paintedKeys()
{
    return QStringList{
        QStringLiteral("allAboard"),      // "All aboard 4:30 - ..."
        QStringLiteral("clockLabel"),     // the "2:47" header
        QStringLiteral("groupTitle"),     // "YOUR GROUP"
        QStringLiteral("leaveBy"),        // the big "3:05"
        QStringLiteral("locationMeta"),   // "Suggested: walk to pier ..."
        QStringLiteral("locationTitle"),  // "You're near the Citadel"
        QStringLiteral("portTitle"),      // which port the plate is of
        QStringLiteral("positionLabel"),  // "GPS"
        QStringLiteral("shipTimeLabel"),  // "ship time"
        QStringLiteral("slackLine"),      // "Plenty of time if you leave soon"
        QStringLiteral("travelMeta"),     // "17 min walk + buffer" - the one that went stale
    };
}

/// A recorded key the leave-by page does not paint, with the reason. Recorded
/// so the plate names which port it is of; the leave-by screen itself shows the
/// place through `locationTitle`, never through `portTitle` (LeaveByScreen.qml
/// binds no such property). Anything else in paintedKeys() must be reachable
/// from a painted property, or the binding case below fails.
QStringList unpaintedKeys()
{
    return QStringList{QStringLiteral("portTitle")};
}

/// Every recorded key mapped to the string the look-locked page actually paints
/// it into. Two keys share one property on purpose: `clockLabel` and
/// `shipTimeLabel` are joined into the header line, and `allAboard` and
/// `travelMeta` into the meta line under the numeral.
QHash<QString, QString> paintedValues(const LeaveByViewModel &vm,
                                      const QJsonObject &fixtureDay)
{
    const QString clockLabel = fixtureDay.value(QStringLiteral("clockLabel")).toString();
    const QString shipLabel = fixtureDay.value(QStringLiteral("shipTimeLabel")).toString();
    const QString allAboard = fixtureDay.value(QStringLiteral("allAboard")).toString();
    const QString travelMeta = fixtureDay.value(QStringLiteral("travelMeta")).toString();
    // The two composed lines are rebuilt from the RECORDED halves and compared
    // whole, so a half that stopped being bound moves the composed string and
    // is caught by the key it belongs to.
    QHash<QString, QString> out;
    out.insert(QStringLiteral("clockLabel"),
               vm.clockLine() == clockLabel + QLatin1Char(' ') + shipLabel ? clockLabel
                                                                          : vm.clockLine());
    out.insert(QStringLiteral("shipTimeLabel"),
               vm.clockLine() == clockLabel + QLatin1Char(' ') + shipLabel ? shipLabel
                                                                          : vm.clockLine());
    const QString meta = QStringLiteral("All aboard %1 %2 %3")
                             .arg(allAboard, QString(QChar(0x00B7)), travelMeta);
    out.insert(QStringLiteral("allAboard"),
               vm.leaveByMeta() == meta ? allAboard : vm.leaveByMeta());
    out.insert(QStringLiteral("travelMeta"),
               vm.leaveByMeta() == meta ? travelMeta : vm.leaveByMeta());
    out.insert(QStringLiteral("groupTitle"), vm.groupTitle());
    out.insert(QStringLiteral("leaveBy"), vm.leaveBy());
    out.insert(QStringLiteral("locationMeta"), vm.locationMeta());
    out.insert(QStringLiteral("locationTitle"), vm.locationTitle());
    out.insert(QStringLiteral("positionLabel"), vm.positionLabel());
    out.insert(QStringLiteral("slackLine"), vm.slackLine());
    return out;
}

/// The one comparison this guard is made of, factored out so the rejection
/// case can run it against a planted stale value instead of asserting about
/// the assertion.
QStringList staleKeys(const QJsonObject &fields, const QJsonObject &day)
{
    QStringList stale;
    for (const QString &key : paintedKeys()) {
        if (fields.value(key).toString() != day.value(key).toString())
            stale.append(key);
    }
    return stale;
}

} // namespace

class TstLookLockPlates : public QObject
{
    Q_OBJECT

private slots:
    void theFingerprintSitsBesideThePlates();
    void everyPlateItNamesExists();
    void itRecordsExactlyThePaintedKeys();
    void everyRecordedValueMatchesTheLiveFixture();
    void itRecordsTheGroupRowsThePlatesPaint();
    void everyRecordedKeyStillReachesThePaintedPage();
    void aChangedFixtureValueIsCaught();
    void everyPlatedPageHasFiveDistinctPlates();

private slots:
    void cleanup();
};

void TstLookLockPlates::everyPlatedPageHasFiveDistinctPlates()
{
    // Every page client/tools/capture-look-lock.ps1 can plate has one PNG per
    // skin, and no two of them are the same bytes.
    //
    // Both halves have failed before. Five of the six leave-by plates were once
    // mislabelled, two of them byte-identical, because a dropped Ctrl+T was
    // absorbed in a hand capture. And on 2026-09-05 the ports, pack and memories
    // plates were found to have been captured from the stale client/_work/build
    // binary: their skin-assertion pixel was navy on that build and is kraft on
    // this tree, so the assertion could not have been running against what the
    // app paints. The page list is read out of the script, so a page added there
    // and never plated fails here.
    const QString script = QDir(QStringLiteral(TP_REPO_ROOT))
                               .filePath(QStringLiteral("client/tools/capture-look-lock.ps1"));
    QFile file(script);
    QVERIFY2(file.open(QIODevice::ReadOnly | QIODevice::Text), qPrintable(script));
    const QString text = QString::fromUtf8(file.readAll());
    const QRegularExpression set(QStringLiteral("ValidateSet[(]([^)]*)[)]"));
    const QRegularExpressionMatch found = set.match(text);
    QVERIFY2(found.hasMatch(), "capture-look-lock.ps1 declares no page set");
    QStringList pages;
    const QRegularExpression quoted(QStringLiteral("\"([a-z]+)\""));
    QRegularExpressionMatchIterator it = quoted.globalMatch(found.captured(1));
    while (it.hasNext())
        pages.append(it.next().captured(1));
    QVERIFY2(pages.size() >= 5, qPrintable(QStringLiteral("page set is %1").arg(pages.join(','))));
    QVERIFY(pages.contains(QStringLiteral("screening")));

    const QStringList skins{QStringLiteral("programme"), QStringLiteral("port"),
                            QStringLiteral("deck"), QStringLiteral("night"),
                            QStringLiteral("plain")};
    for (const QString &page : pages) {
        QSet<QByteArray> seen;
        for (const QString &skin : skins) {
            const QString name = page + QLatin1Char('-') + skin + QStringLiteral(".png");
            const QString path = QDir(lookLockDir()).filePath(name);
            QVERIFY2(QFile::exists(path), qPrintable(name + QStringLiteral(" is not on disk")));
            QFile plate(path);
            QVERIFY2(plate.open(QIODevice::ReadOnly), qPrintable(name));
            const QByteArray bytes = plate.readAll();
            QVERIFY2(!bytes.isEmpty(), qPrintable(name + QStringLiteral(" is empty")));
            QVERIFY2(!seen.contains(bytes),
                     qPrintable(name + QStringLiteral(" is a byte copy of another skin's plate")));
            seen.insert(bytes);
        }
    }
}

void TstLookLockPlates::cleanup()
{
    // Look-lock is a process static. A case that set it would otherwise decide
    // what the next one measures.
    SkinController::setLookLock(false);
}

void TstLookLockPlates::theFingerprintSitsBesideThePlates()
{
    QVERIFY2(QFile::exists(fingerprintPath()),
             "client/docs/look-lock/leaveby-fixture.json is missing: the plates "
             "carry no record of the fixture they were captured from");
    const QJsonObject fingerprint = readObject(fingerprintPath());
    QVERIFY2(!fingerprint.isEmpty(), "leaveby-fixture.json is not a JSON object");
    QVERIFY(!fingerprint.value(QStringLiteral("capturedOn")).toString().isEmpty());
}

void TstLookLockPlates::everyPlateItNamesExists()
{
    const QJsonObject fingerprint = readObject(fingerprintPath());
    const QJsonArray plates = fingerprint.value(QStringLiteral("plates")).toArray();
    QVERIFY2(plates.size() >= 5, "the fingerprint names fewer plates than there are skins");
    for (const QJsonValue &value : plates) {
        const QString name = value.toString();
        const QString path = QDir(lookLockDir()).filePath(name);
        QVERIFY2(QFile::exists(path), qPrintable(QStringLiteral("plate missing: ") + name));
        QVERIFY2(QFileInfo(path).size() > 1024,
                 qPrintable(QStringLiteral("plate is too small to be a capture: ") + name));
    }
}

void TstLookLockPlates::itRecordsExactlyThePaintedKeys()
{
    const QJsonObject fields =
        readObject(fingerprintPath()).value(QStringLiteral("fields")).toObject();
    QStringList recorded = fields.keys();
    recorded.sort();
    QStringList expected = paintedKeys();
    expected.sort();
    QCOMPARE(recorded, expected);
}

void TstLookLockPlates::everyRecordedValueMatchesTheLiveFixture()
{
    const QJsonObject fields =
        readObject(fingerprintPath()).value(QStringLiteral("fields")).toObject();
    const QJsonObject day = liveDay(readObject(QStringLiteral(TP_FIXTURE_JSON)));
    QVERIFY2(!day.isEmpty(), "the fixture has no day on its own liveDate");

    const QStringList stale = staleKeys(fields, day);
    QStringList detail;
    for (const QString &key : stale) {
        detail.append(QStringLiteral("%1: captured \"%2\", fixture now \"%3\"")
                          .arg(key, fields.value(key).toString(), day.value(key).toString()));
    }
    QVERIFY2(stale.isEmpty(),
             qPrintable(QStringLiteral("look-lock plates are stale. %1. Re-capture the "
                                       "plates and update docs/look-lock/leaveby-fixture.json.")
                            .arg(detail.join(QStringLiteral("; ")))));
}

void TstLookLockPlates::itRecordsTheGroupRowsThePlatesPaint()
{
    // The group card is a list, so it cannot ride in `fields`. A row added,
    // dropped or reworded changes the plate just as surely as travelMeta does.
    const QJsonArray recorded =
        readObject(fingerprintPath()).value(QStringLiteral("groupRows")).toArray();
    const QJsonObject day = liveDay(readObject(QStringLiteral(TP_FIXTURE_JSON)));
    const QJsonArray live = day.value(QStringLiteral("groupRows")).toArray();

    QStringList recordedLines;
    for (const QJsonValue &value : recorded)
        recordedLines.append(value.toString());
    QStringList liveLines;
    for (const QJsonValue &value : live)
        liveLines.append(value.toObject().value(QStringLiteral("line")).toString());

    QVERIFY2(!liveLines.isEmpty(), "the live day has no group rows");
    QVERIFY2(recordedLines == liveLines,
             qPrintable(QStringLiteral("look-lock plates are stale on the group card: "
                                       "captured [%1], fixture now [%2]")
                            .arg(recordedLines.join(QStringLiteral(" | ")),
                                 liveLines.join(QStringLiteral(" | ")))));
}

void TstLookLockPlates::everyRecordedKeyStillReachesThePaintedPage()
{
    // The binding half. The record only equals what the plates painted while
    // look-lock keeps binding each of these keys from the fixture. Leave one
    // key on the engine path - travelMeta is the one that already went stale
    // once - and the plates would show "15 min taxi + buffer" while this file
    // went on recording "17 min walk + buffer" and the gate stayed green.
    FixtureTrip trip(nullptr);
    QVERIFY(trip.load(QStringLiteral(TP_FIXTURE_JSON)));
    FixtureRepository repo(&trip);

    SkinController::setLookLock(true);
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(&repo);

    const QJsonObject fields =
        readObject(fingerprintPath()).value(QStringLiteral("fields")).toObject();
    const QJsonObject day = liveDay(readObject(QStringLiteral(TP_FIXTURE_JSON)));
    QVERIFY2(!day.isEmpty(), "the fixture has no day on its own liveDate");

    const QHash<QString, QString> painted = paintedValues(vm, day);
    // Neither list may rot: every painted key is covered or cited, and a
    // citation for a key that IS painted is itself a failure.
    QStringList covered = painted.keys() + unpaintedKeys();
    covered.sort();
    QStringList expected = paintedKeys();
    expected.sort();
    QCOMPARE(covered, expected);

    for (const QString &key : paintedKeys()) {
        if (unpaintedKeys().contains(key))
            continue;
        QCOMPARE(painted.value(key), fields.value(key).toString());
    }

    // And the group card, which is a list rather than a field.
    QVERIFY(vm.groupRows());
    QCOMPARE(vm.groupRows()->rowCount(),
             readObject(fingerprintPath()).value(QStringLiteral("groupRows")).toArray().size());
}

void TstLookLockPlates::aChangedFixtureValueIsCaught()
{
    // The rejection case. A gate whose failure path is never exercised is a
    // gate nobody has seen work - and this whole test exists because no gate
    // existed at all. Runs staleKeys against a fingerprint whose travelMeta
    // still says 18, the exact value the six plates went stale on.
    const QJsonObject day = liveDay(readObject(QStringLiteral(TP_FIXTURE_JSON)));
    QJsonObject planted =
        readObject(fingerprintPath()).value(QStringLiteral("fields")).toObject();
    QVERIFY(staleKeys(planted, day).isEmpty());

    planted.insert(QStringLiteral("travelMeta"), QStringLiteral("18 min walk + buffer"));
    QCOMPARE(staleKeys(planted, day), QStringList{QStringLiteral("travelMeta")});

    // A dropped key is a mismatch too, not a silent pass.
    planted.remove(QStringLiteral("travelMeta"));
    QCOMPARE(staleKeys(planted, day), QStringList{QStringLiteral("travelMeta")});
}

QTEST_MAIN(TstLookLockPlates)
#include "tst_look_lock_plates.moc"
