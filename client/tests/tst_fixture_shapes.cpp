// The fixture SET, not one fixture.
//
// TDD step 4.6 asks for the offline read proven across more than one shape of
// trip. Until now client/fixtures/ held exactly one file, escape_day6.json, a
// seventeen-day cruise, so every offline assertion in the suite was an
// assertion about cruise data. Phase G (B-11) made that a live hole rather than
// a theoretical one: the vocabulary pack grew `drive` and `rest`, the server
// gate grew host/tests/fixtures/roadtrip-trip-data.js to exercise them, and the
// client grew nothing. A day kind the client cannot paint would have looked
// exactly like a day kind no fixture happened to carry.
//
// So this file gates the fixture directory against the pack rather than against
// a number. `day_kinds` in kit/data/vocabulary/packs is the authority: every
// value in it must appear in some fixture, and no fixture may carry a value it
// does not declare. A seventh day kind fails here until a fixture carries it,
// and a fixture typo fails here rather than painting an empty hero at sea.
//
// Everything below reads the disk and the compiled-in qrc. No network, which is
// the other half of step 4.6 and is enforced structurally by verify-ui.ps1's
// no-network sweep.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QRegularExpression>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>

#include "FixtureTrip.h"
#include "HeroResolve.h"
#include "TripData.h"

namespace {

QString fixturesDir()
{
    return QDir(QStringLiteral(TP_CLIENT_ROOT)).filePath(QStringLiteral("fixtures"));
}

QStringList fixtureFiles()
{
    QDir dir(fixturesDir());
    QStringList names = dir.entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Name);
    return names;
}

QByteArray readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return QByteArray();
    return file.readAll();
}

/// The vocabulary pack the tree ships. Packs are named `YYYY.MM.N.json` and a
/// second version may land beside the first, so the newest is picked by
/// comparing the dotted segments as numbers - lexicographic order would put
/// 2026.09.10 below 2026.09.2 and silently gate against the older pack.
QVector<int> versionOf(const QString &baseName)
{
    QVector<int> parts;
    const QStringList fields = baseName.split(QLatin1Char('.'));
    for (const QString &field : fields)
        parts.append(field.toInt());
    return parts;
}

bool newerThan(const QVector<int> &a, const QVector<int> &b)
{
    for (int i = 0; i < a.size() || i < b.size(); ++i) {
        const int left = i < a.size() ? a.at(i) : 0;
        const int right = i < b.size() ? b.at(i) : 0;
        if (left != right)
            return left > right;
    }
    return false;
}

QJsonObject vocabularyPack()
{
    const QDir dir(QDir(QStringLiteral(TP_REPO_ROOT))
                       .filePath(QStringLiteral("kit/data/vocabulary/packs")));
    QString best;
    QVector<int> bestVersion;
    const QStringList names = dir.entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Name);
    for (const QString &name : names) {
        const QVector<int> version = versionOf(QFileInfo(name).completeBaseName());
        if (best.isEmpty() || newerThan(version, bestVersion)) {
            best = name;
            bestVersion = version;
        }
    }
    if (best.isEmpty())
        return QJsonObject();
    return QJsonDocument::fromJson(readFile(dir.filePath(best))).object();
}

QSet<QString> stringSet(const QJsonArray &array)
{
    QSet<QString> out;
    for (const QJsonValue &value : array)
        out.insert(value.toString());
    return out;
}

QStringList sorted(const QSet<QString> &values)
{
    QStringList out(values.begin(), values.end());
    out.sort();
    return out;
}

/// Every day of one fixture file, read off disk with the loader the app uses.
QVector<TripData> daysOf(const QString &fileName)
{
    FixtureTrip trip(nullptr);
    if (!trip.load(QDir(fixturesDir()).filePath(fileName)))
        return {};
    return trip.days();
}

} // namespace

class TstFixtureShapes : public QObject
{
    Q_OBJECT

private slots:
    void moreThanOneTripShapeIsOnDisk();
    void everyFixtureIsLabelledADesignFixture();
    void fixtureDayKindsAreTotalOverTheVocabularyPack();
    void everyFixtureDayPaintsItsIdentityOffline();
    void fixtureDiaryDoesNotInventPersonalEvents();
    void everyFixtureDayResolvesAHero();
    void everyFixtureOnDiskIsCompiledIntoTheBinary();
    void onlyOneDayKindCarriesADepartureDeadline();
};

/// The blunt half of step 4.6. One file is one trip shape however many days it
/// holds, and every offline assertion in the suite reads the same seventeen
/// cruise days.
void TstFixtureShapes::moreThanOneTripShapeIsOnDisk()
{
    const QStringList files = fixtureFiles();
    QVERIFY2(files.size() >= 2,
             qPrintable(QStringLiteral("client/fixtures/ holds %1 file(s): %2. The offline "
                                       "read is proven against one trip shape only.")
                            .arg(files.size())
                            .arg(files.join(QStringLiteral(", ")))));
}

/// verify-ui.ps1 gates this label so a real sync payload cannot be dropped in
/// as a fixture. It gated escape_day6.json by name; a second fixture would have
/// been ungated. This is the C++ half, total over the directory.
void TstFixtureShapes::everyFixtureIsLabelledADesignFixture()
{
    const QStringList files = fixtureFiles();
    QVERIFY(!files.isEmpty());
    for (const QString &name : files) {
        const QJsonObject root =
            QJsonDocument::fromJson(readFile(QDir(fixturesDir()).filePath(name))).object();
        QCOMPARE(root.value(QStringLiteral("label")).toString(),
                 QStringLiteral("design fixture - not sync"));
    }
}

/// Both directions, so neither list can rot past the other: a pack value with
/// no fixture is an unpainted day kind, and a fixture value the pack does not
/// declare is a typo or a word the server would refuse.
void TstFixtureShapes::fixtureDayKindsAreTotalOverTheVocabularyPack()
{
    const QJsonObject pack = vocabularyPack();
    QVERIFY2(!pack.isEmpty(), "no vocabulary pack under kit/data/vocabulary/packs");
    const QSet<QString> declared = stringSet(pack.value(QStringLiteral("day_kinds")).toArray());
    QVERIFY(!declared.isEmpty());

    QSet<QString> carried;
    for (const QString &name : fixtureFiles()) {
        for (const TripData &day : daysOf(name)) {
            QVERIFY2(!day.dayKind.isEmpty(),
                     qPrintable(QStringLiteral("%1 has a day with no dayKind").arg(name)));
            carried.insert(day.dayKind);
        }
    }

    QCOMPARE(sorted(carried), sorted(declared));
}

/// A fixture that loads and paints nothing is not coverage. Every day of every
/// fixture has to carry the identity chrome the Today screen reads.
void TstFixtureShapes::everyFixtureDayPaintsItsIdentityOffline()
{
    for (const QString &name : fixtureFiles()) {
        const QVector<TripData> days = daysOf(name);
        QVERIFY2(!days.isEmpty(), qPrintable(name));
        for (const TripData &day : days) {
            const QString where = QStringLiteral("%1 day %2").arg(name).arg(day.dayNumber);
            QVERIFY2(day.date.isValid(), qPrintable(where + QStringLiteral(": no date")));
            QVERIFY2(day.dayNumber > 0, qPrintable(where + QStringLiteral(": no dayNumber")));
            QVERIFY2(!day.portTitle.isEmpty(), qPrintable(where + QStringLiteral(": no title")));
            QVERIFY2(!day.postcardNote.isEmpty(), qPrintable(where + QStringLiteral(": no note")));
            QVERIFY2(!day.occasions.isEmpty(), qPrintable(where + QStringLiteral(": no diary")));
        }
    }
}

/// The diary is the ship's program, not a demo calendar. Old Town walk,
/// Market at the Pier, and Pool / open deck were invented personal events
/// the traveler did not choose. A fixture that paints them is a dummy
/// calendar. He puts his own events on.
void TstFixtureShapes::fixtureDiaryDoesNotInventPersonalEvents()
{
    const QRegularExpression forbidden(
        QStringLiteral("old town walk|market at the pier|pool\\s*/\\s*open deck|pool open deck"),
        QRegularExpression::CaseInsensitiveOption);
    QVERIFY(forbidden.isValid());
    for (const QString &name : fixtureFiles()) {
        for (const TripData &day : daysOf(name)) {
            for (const Occasion &occ : day.occasions) {
                const QString blob = occ.name + QLatin1Char('\n') + occ.note
                                     + QLatin1Char('\n') + occ.detail;
                QVERIFY2(!forbidden.match(blob).hasMatch(),
                         qPrintable(QStringLiteral("%1 day %2 paints invented event %3")
                                        .arg(name)
                                        .arg(day.dayNumber)
                                        .arg(occ.name)));
            }
        }
    }
}

/// The hero ladder ends in a day-kind plate. The plate set was four names
/// chosen when every day kind was a cruise day kind, so a `drive` day resolved
/// HeroTier::Empty and painted bare ground with nothing to say it had.
void TstFixtureShapes::everyFixtureDayResolvesAHero()
{
    FixtureTrip *bundled = FixtureTrip::instance();
    const QHash<QString, ArtworkEntry> manifest = bundled->manifest();
    for (const QString &name : fixtureFiles()) {
        for (const TripData &day : daysOf(name)) {
            const HeroRef ref = resolveHero(day, manifest);
            QVERIFY2(ref.tier != HeroTier::Empty,
                     qPrintable(QStringLiteral("%1 day %2 (kind %3) resolves no hero")
                                    .arg(name)
                                    .arg(day.dayNumber)
                                    .arg(day.dayKind)));
        }
    }
}

/// A fixture on disk that nothing compiles in is a file the app cannot open.
/// The qrc list lives in kit/cmake/TpAddTest.cmake for tests and in
/// app/CMakeLists.txt for the app; verify-ui.ps1 holds those two to each other,
/// and this holds the compiled one to the directory.
void TstFixtureShapes::everyFixtureOnDiskIsCompiledIntoTheBinary()
{
    for (const QString &name : fixtureFiles()) {
        const QString qrc = QStringLiteral(":/qt/qml/TripPlanner/fixtures/") + name;
        QVERIFY2(QFile::exists(qrc), qPrintable(name + QStringLiteral(" is not in the qrc")));
    }
}

/// A rot alarm, not a behaviour test. features/leave-by/LeaveByEngine.cpp names
/// `port` to decide whether a day has a leave-by at all. That reads the right
/// answer only while `port` is the one day kind the pack flags with
/// has_departure_deadline. The moment the pack flags a second one, this fails
/// and names the line to change, instead of the new kind silently painting no
/// leave-by on a day that has a deadline.
void TstFixtureShapes::onlyOneDayKindCarriesADepartureDeadline()
{
    const QJsonObject flags =
        vocabularyPack().value(QStringLiteral("day_kind_flags")).toObject();
    QVERIFY(!flags.isEmpty());
    QStringList withDeadline;
    for (auto it = flags.begin(); it != flags.end(); ++it) {
        if (it.value().toObject().value(QStringLiteral("has_departure_deadline")).toBool())
            withDeadline.append(it.key());
    }
    withDeadline.sort();
    QCOMPARE(withDeadline, QStringList{QStringLiteral("port")});
}

QTEST_MAIN(TstFixtureShapes)
#include "tst_fixture_shapes.moc"
