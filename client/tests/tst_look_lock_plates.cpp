// The look-lock plates under client/docs/look-lock/ are captured by hand from a
// real window. Nothing in the build produces them, so nothing in the build knew
// when they stopped telling the truth: the walk pipeline moved the Halifax
// fixture from 18 to 17 minutes and six PNGs went on painting "18 min walk +
// buffer" for weeks, silently.
//
// This is the seam that was missing. leaveby-fixture.json sits beside the
// plates and records, verbatim, the leave-by strings the capture painted. This
// test reads the same strings out of the live fixture and compares. Change
// travelMeta and this test fails, naming the key, the recorded value and the
// live one - so the fixture edit and the re-capture land together or not at all.
//
// It deliberately does NOT compare pixels. A pixel gate would fail on a font
// hint or a driver change and teach everyone to ignore it. What the plates owe
// the tree is the DATA VERSION they were captured from, and that is a string
// comparison.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QStringList>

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
    void aChangedFixtureValueIsCaught();
};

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
