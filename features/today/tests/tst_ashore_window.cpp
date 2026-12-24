// Brief 12 K2, K3, K5, K22. AshoreWindow is the one place the ashore sentence
// is spelled, and it is pure: no QObject, no Qt UI type, no network, no clock,
// and no parse or twelve-hour formatter of its own.
//
// What this seam has to prove:
//   K3   the locked sentence, byte for byte, including the U+2013 dash with one
//        space each side. The Halifax pair (480, 990) must format to exactly the
//        string the fixture author wrote, or the two silently drift.
//   K5   one bound is no window. Structural, not a runtime check: no branch
//        emits a prefix, a first clock, or a dash before both halves exist, so
//        "ashore 8:00 -" is not producible by any input.
//   K18  an overnight pair is two clocks and no date. The formatter never
//        reasons about which day a minute belongs to.
//   K22  the h12 wrap and the hand parse live in TimeDomain.cpp and nowhere
//        else. Guard A names the allowed call sites; Guard B forbids a second
//        body, which is the one that actually stops a copy.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QString>
#include <QStringList>

#include <climits>
#include <optional>

#include "AshoreWindow.h"
#include "FixtureTrip.h"
#include "TimeDomain.h"

namespace {

/// The K3 sentence, assembled the way production assembles it, with the dash as
/// a code point so this test file stays ASCII.
QString ashore(const char *open, const char *close)
{
    return QStringLiteral("ashore ") + QString::fromLatin1(open)
        + QLatin1Char(' ') + QChar(0x2013) + QLatin1Char(' ')
        + QString::fromLatin1(close);
}

QString readSource(const QString &relative)
{
    QFile source(QStringLiteral(TP_REPO_ROOT) + QLatin1Char('/') + relative);
    if (!source.open(QIODevice::ReadOnly | QIODevice::Text))
        return QString();
    return QString::fromUtf8(source.readAll());
}

/// The same source with every `//` comment removed. The purity guard is about
/// what the file compiles, not about what its doc comment is allowed to name:
/// a comment that says "no QObject here" must not read as a QObject.
QString withoutComments(const QString &source)
{
    QStringList kept;
    const QStringList lines = source.split(QLatin1Char('\n'));
    kept.reserve(lines.size());
    for (const QString &line : lines) {
        const int slashes = line.indexOf(QStringLiteral("//"));
        kept.append(slashes < 0 ? line : line.left(slashes));
    }
    return kept.join(QLatin1Char('\n'));
}

/// Every .cpp/.h under kit/client/host/features/app whose text contains `token`,
/// as paths relative to the repo, sorted. Tests stay out of the sweep.
QStringList sourcesContaining(const QString &token)
{
    const QString repo = QStringLiteral(TP_REPO_ROOT);
    const QDir base(repo);
    const QStringList homes{QStringLiteral("kit"), QStringLiteral("client"),
                            QStringLiteral("host"), QStringLiteral("features"),
                            QStringLiteral("app")};
    QStringList hits;
    for (const QString &home : homes) {
        QDirIterator it(repo + QLatin1Char('/') + home,
                        {QStringLiteral("*.cpp"), QStringLiteral("*.h")}, QDir::Files,
                        QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString path = it.next();
            const QString rel = base.relativeFilePath(path).replace(QLatin1Char('\\'),
                                                                    QLatin1Char('/'));
            if (rel.contains(QLatin1String("/tests/"))
                || rel.startsWith(QLatin1String("tests/"))
                || rel.contains(QLatin1String("/_work/"))
                || rel.startsWith(QLatin1String("_work/"))
                || rel.contains(QLatin1String("/CMakeFiles/"))
                || rel.startsWith(QLatin1String("CMakeFiles/"))
                || rel.contains(QLatin1String("/pb_hooks/"))
                || rel.contains(QLatin1String("/pb_migrations/")))
                continue;
            QFile file(path);
            if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
                continue;
            if (withoutComments(QString::fromUtf8(file.readAll())).contains(token))
                hits.append(base.relativeFilePath(file.fileName()).replace(QLatin1Char('\\'),
                                                                           QLatin1Char('/')));
        }
    }
    hits.sort();
    return hits;
}

/// One file allowed to contain one body shape, and why. The reason is a field
/// rather than a comment so the guard can require it: an exemption with an
/// empty `why` fails, which is what makes an uncited exemption unwritable.
struct Exemption
{
    const char *file;
    const char *why;
};

/// One body shape a clock is built out of, and the complete list of files under
/// client/src allowed to contain it. Guard B compares the sweep against this
/// list by equality, not by containment: an entry naming a file that no longer
/// carries the shape fails too, so the allowlist cannot rot into a blanket
/// exemption the way the server's NOT_YET_GATED did.
struct ClockShape
{
    const char *shape;
    const char *what;
    QVector<Exemption> allowed;
};

/// The canonical bodies. Everything else in the table below is an exemption.
const Exemption kCanonical{"kit/TimeDomain.cpp",
                           "the canonical body - TDD 01 6.4.3, Plane 4"};

QVector<ClockShape> clockShapes()
{
    // ArtworkEnsure::startFromTime runs the other way: a display string with a
    // meridiem ("3:57 PM", and the curator's unpadded "9:00") to a 24-hour key
    // fragment, never to minutes. It holds neither canonical body - no h12
    // wrap, no strict index-2 parse - so it is not a copy of either, and it
    // stays banned from both shapes below. It must not route through
    // TimeDomain: TimeDomain::parseShipHhmm is strict by design (Brief 05 K12),
    // and its answer for the values startFromTime tolerates is -1. Its output
    // is not painted, it is slugged into the artwork subject key
    // "occasions:<date>/<start>/<label>" (SubjectKeys.cpp) that
    // ArtworkCache stores files under and TodayViewModel looks them
    // up by, so a stricter parse would silently change keys and orphan every
    // cached occasion plate. Tolerance is the contract here, not an oversight.
    const Exemption ensure{"host/SubjectKeys.cpp",
                           "display time to artwork subject key, never a clock"};
    return {
        {"% 12", "the twelve-hour wrap", {kCanonical}},
        {"+ 11", "the twelve-hour wrap", {kCanonical}},
        {".at(2)",
         "the index-2 colon test",
         {kCanonical,
          {"kit/AppVersion.h",
           "version segments after split('.'), not a ship clock"}}},
        {"left(2)", "the padded-hour slice", {kCanonical}},
        {"mid(3, 2)", "the padded-minute slice", {kCanonical}},
        {"\":\"", "a colon string a clock could be split on", {}},
        {"':'",
         "a colon char a clock could be split on",
         {{"client/ArtworkCache.cpp",
           "section(':', -1) takes the tail of a subject key, not a time"},
          {"host/CatalogRemote.cpp",
           "inflightKey joins a one-letter push kind and a row id; a map key, not a clock"},
          ensure,
          {"kit/vendor/auth/src/oauth2.cpp",
           "the SSE field separator (`id:` / `event:` / `data:`), not a clock; "
           "vendored from kvp-shared, where its own suite measures it, and "
           "host/tools/sync-vendored.mjs forbids editing the copy here"},
          {"kit/vendor/core-kernel/src/deviceid.cpp",
           "rejects Windows drive-letter colons in DefaultDeviceIdPath "
           "appFolder, not a clock; vendored from kvp-shared, where its own "
           "suite measures it, and host/tools/sync-vendored.mjs forbids "
           "editing the copy here"},
          kCanonical}},
        {"QRegularExpression",
         "a regex a time string could be matched with",
         {{"host/ArtworkPipelineLog.cpp",
           "redacts secrets out of a log line; no time string reaches it"}}},
        {"\"AM\"",
         "a meridiem decision",
         {ensure,
          {"host/OccasionMapper.cpp",
           "the one meridiem decision (plan decision 5); the wrap and the pad "
           "it wraps are TimeDomain's"}}},
        {"\"PM\"",
         "a meridiem decision",
         {ensure,
          {"host/OccasionMapper.cpp",
           "the one meridiem decision (plan decision 5); the wrap and the pad "
           "it wraps are TimeDomain's"}}},
    };
}

} // namespace

class TstAshoreWindow : public QObject
{
    Q_OBJECT

private slots:
    // Seam 1 - format
    void formatsTheHalifaxPair();
    void formatsAcrossTheDay();
    void formatsAnOvernightPairAsTwoClocks();
    void formatsEqualBounds();
    void oneMissingBoundIsNoWindow();
    void anOutOfRangeMinuteIsNoWindow();
    void neverEmitsAHalfSentence();

    // Seam 2 - K22 purity, structural
    void noSecondClockBodyAnywhereUnderSrc();
    void ashoreWindowKeepsNoSecondBody();
    void ashoreWindowCallsTimeDomain();
    void ashoreWindowIsNotAQtObject();
    void ashoreWindowSourceStaysAscii();
    void parseCallSitesAreTheNamedOnes();

    // Seam 3 - fixture agreement
    void theFixtureSentenceIsWhatTheFormatterProduces();
    void theFixtureDisplayAllAboardMatchesItsHhmm();
};

void TstAshoreWindow::formatsTheHalifaxPair()
{
    // The pin. 08:00 and 16:30 are what the seed writes on every Escape port
    // day, and this string is what escape_day6.json already carries.
    QCOMPARE(AshoreWindow::format(480, 990), ashore("8:00", "4:30"));
}

void TstAshoreWindow::formatsAcrossTheDay()
{
    QCOMPARE(AshoreWindow::format(545, 1020), ashore("9:05", "5:00"));
    QCOMPARE(AshoreWindow::format(0, 720), ashore("12:00", "12:00"));
    QCOMPARE(AshoreWindow::format(0, 1439), ashore("12:00", "11:59"));
}

void TstAshoreWindow::formatsAnOvernightPairAsTwoClocks()
{
    // K18. The window may cross midnight; the sentence is still two clocks and
    // carries no date, so the formatter needs no calendar to answer.
    QCOMPARE(AshoreWindow::format(1320, 60), ashore("10:00", "1:00"));
}

void TstAshoreWindow::formatsEqualBounds()
{
    // Degenerate but representable: a zero-length window is still a window, and
    // deciding it is nonsense is the server check's job, not the painter's.
    QCOMPARE(AshoreWindow::format(480, 480), ashore("8:00", "8:00"));
}

void TstAshoreWindow::oneMissingBoundIsNoWindow()
{
    // K5. A sea day, a port day the curator only half-filled, and a day with
    // nothing at all all paint nothing.
    QVERIFY(AshoreWindow::format(std::nullopt, 990).isEmpty());
    QVERIFY(AshoreWindow::format(480, std::nullopt).isEmpty());
    QVERIFY(AshoreWindow::format(std::nullopt, std::nullopt).isEmpty());
}

void TstAshoreWindow::anOutOfRangeMinuteIsNoWindow()
{
    // K5 again, on the other side: a present but unusable minute is not a
    // clock, so it is not half a sentence either. Both bounds are driven, so
    // neither arm of the emptiness test is untested.
    QVERIFY(AshoreWindow::format(1440, 990).isEmpty());
    QVERIFY(AshoreWindow::format(-1, 990).isEmpty());
    QVERIFY(AshoreWindow::format(480, 1440).isEmpty());
    QVERIFY(AshoreWindow::format(480, -1).isEmpty());
    QVERIFY(AshoreWindow::format(INT_MIN, INT_MAX).isEmpty());
}

void TstAshoreWindow::neverEmitsAHalfSentence()
{
    // K5 as an invariant rather than as a list: over every combination of a
    // valid, an out-of-range, and an absent bound, the answer is either the
    // whole sentence or nothing. A prefix without a dash cannot appear.
    const QVector<std::optional<int>> bounds{
        std::optional<int>(480), std::optional<int>(990), std::optional<int>(0),
        std::optional<int>(1439), std::optional<int>(1440),
        std::optional<int>(-1), std::nullopt,
    };
    for (const std::optional<int> &open : bounds) {
        for (const std::optional<int> &close : bounds) {
            const QString out = AshoreWindow::format(open, close);
            if (out.isEmpty())
                continue;
            QVERIFY(out.startsWith(QStringLiteral("ashore ")));
            QCOMPARE(out.count(QChar(0x2013)), 1);
            const QStringList halves =
                out.mid(7).split(QLatin1Char(' ') + QString(QChar(0x2013))
                                 + QLatin1Char(' '));
            QCOMPARE(halves.size(), 2);
            QVERIFY(!halves.at(0).isEmpty());
            QVERIFY(!halves.at(1).isEmpty());
            QCOMPARE(halves.at(0), TimeDomain::formatShip12(*open));
            QCOMPARE(halves.at(1), TimeDomain::formatShip12(*close));
        }
    }
}

void TstAshoreWindow::noSecondClockBodyAnywhereUnderSrc()
{
    // Guard B, and the only guard in this file that can see a copy. Guard A
    // sweeps the whole tree but matches "TimeDomain::", which a hand-rolled
    // body does not contain by definition; the two per-file checks below read
    // one named file each, so a copy in a third file passes both. This sweeps
    // every .cpp and .h under client/src for the shapes a clock is built out
    // of, and every file that carries one is named here with its reason.
    // Every mismatch is collected before anything fails, so one run names the
    // whole list rather than the first shape that happens to sort early.
    QStringList problems;
    for (const ClockShape &shape : clockShapes()) {
        QStringList allowed;
        for (const Exemption &exempt : shape.allowed) {
            const QString file = QString::fromLatin1(exempt.file);
            if (QString::fromLatin1(exempt.why).trimmed().isEmpty()) {
                problems.append(QStringLiteral("%1: %2 is exempt with no reason")
                                    .arg(QString::fromLatin1(shape.shape), file));
            }
            allowed.append(file);
        }
        allowed.sort();
        const QStringList found = sourcesContaining(QString::fromLatin1(shape.shape));
        if (found != allowed) {
            problems.append(
                QStringLiteral("%1 (%2): allowed [%3], found [%4]")
                    .arg(QString::fromLatin1(shape.shape),
                         QString::fromLatin1(shape.what),
                         allowed.join(QStringLiteral(", ")),
                         found.join(QStringLiteral(", "))));
        }
    }
    QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QStringLiteral(" | "))));
}

void TstAshoreWindow::ashoreWindowKeepsNoSecondBody()
{
    // Guard B. The h12 wrap and the hand parse exist in exactly one file, and
    // this is not it. A call site of the shared function is reuse; a second
    // body is the K22 defect one file over.
    const QString body =
        withoutComments(readSource(QStringLiteral("kit/AshoreWindow.cpp")));
    QVERIFY(!body.isEmpty());
    QVERIFY(!body.contains(QStringLiteral("+ 11) % 12")));
    QVERIFY(!body.contains(QStringLiteral(".at(2)")));
    QVERIFY(!body.contains(QStringLiteral("QRegularExpression")));
    QVERIFY(!body.contains(QStringLiteral("\"AM\"")));
    QVERIFY(!body.contains(QStringLiteral("\"PM\"")));
}

void TstAshoreWindow::ashoreWindowCallsTimeDomain()
{
    // Guard A, this file's share: the sentence reaches the canonical clock by
    // name and does not build one.
    const QString body = readSource(QStringLiteral("kit/AshoreWindow.cpp"));
    QVERIFY(body.contains(QStringLiteral("TimeDomain::formatShip12")));
}

void TstAshoreWindow::ashoreWindowIsNotAQtObject()
{
    // Plane 4 purity. A UI type or a network type here would put the sentence
    // on the wrong side of the layering and would drag Qt6::Network into the
    // Domain library, which client/CMakeLists.txt fails the build over.
    const QString header =
        withoutComments(readSource(QStringLiteral("kit/AshoreWindow.h")));
    QVERIFY(!header.isEmpty());
    for (const QString &banned : {QStringLiteral("QObject"), QStringLiteral("Q_OBJECT"),
                                  QStringLiteral("QWidget"), QStringLiteral("QQuick"),
                                  QStringLiteral("QNetwork")}) {
        QVERIFY2(!header.contains(banned), qPrintable(banned));
    }
}

void TstAshoreWindow::ashoreWindowSourceStaysAscii()
{
    // The dash is a code point, never a literal byte, so no compiler codepage
    // guess can change what is painted and nothing non-ASCII migrates out of
    // here into a tool file.
    for (const QString &relative : {QStringLiteral("kit/AshoreWindow.h"),
                                    QStringLiteral("kit/AshoreWindow.cpp")}) {
        const QString body = readSource(relative);
        QVERIFY(!body.isEmpty());
        for (const QChar ch : body)
            QVERIFY2(ch.unicode() < 128, qPrintable(relative));
    }
    QVERIFY(readSource(QStringLiteral("kit/AshoreWindow.cpp"))
                .contains(QStringLiteral("0x2013")));
}

void TstAshoreWindow::parseCallSitesAreTheNamedOnes()
{
    // Guard A, complete. Two parse sites, one per path (fixture and
    // live/last-good), plus the diary's sort. A fifth is an unnamed one and
    // this fails on it.
    QCOMPARE(sourcesContaining(QStringLiteral("TimeDomain::parseShipHhmm")),
             QStringList({QStringLiteral("client/capture/DayBinder.cpp"),
                          QStringLiteral("client/core/RepoTypes.h"),
                          QStringLiteral("features/today/OccasionFilterService.cpp"),
                          QStringLiteral("host/DayTripRepository.cpp"),
                          QStringLiteral("host/OccasionMapper.cpp")}));
    QCOMPARE(sourcesContaining(QStringLiteral("TimeDomain::formatShip12")),
             QStringList({QStringLiteral("features/leave-by/LeaveByEngine.cpp"),
                          QStringLiteral("host/OccasionMapper.cpp"),
                          QStringLiteral("kit/AshoreWindow.cpp")}));

    // Brief 13 PR 2. The leave-by engine formats five clocks and parses none,
    // and it is the only caller of the ship-clock shift. Naming it here is
    // reuse: the list still fails on an unnamed fourth site, and the ViewModel
    // stays off it, which is the point - it is the tempting one.
    QCOMPARE(sourcesContaining(QStringLiteral("TimeDomain::shipTime")),
             QStringList({QStringLiteral("features/leave-by/LeaveByEngine.cpp")}));

    // Named explicitly because these three are the tempting places for a
    // fourth: the painter, and the two layers that carry the strings. None of
    // them parses or formats a clock - they copy, and the seam converts.
    for (const QString &relative : {QStringLiteral("features/today/TodayViewModel.cpp"),
                                    QStringLiteral("kit/DayIdentityProject.cpp"),
                                    QStringLiteral("client/DayIdentityCache.cpp")}) {
        const QString body = withoutComments(readSource(relative));
        QVERIFY2(!body.isEmpty(), qPrintable(relative));
        QVERIFY2(!body.contains(QStringLiteral("TimeDomain::")), qPrintable(relative));
    }
}

void TstAshoreWindow::theFixtureSentenceIsWhatTheFormatterProduces()
{
    // The whole point of the structured keys: the authored display string and
    // the formatter cannot drift, because this compares them.
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(QStringLiteral(TP_FIXTURE_JSON)));
    const TripData day = fixture.data();
    QCOMPARE(day.gangwayOpen, QStringLiteral("08:00"));
    QCOMPARE(day.allAboardHhmm, QStringLiteral("16:30"));

    const int open = TimeDomain::parseShipHhmm(day.gangwayOpen);
    const int close = TimeDomain::parseShipHhmm(day.allAboardHhmm);
    QVERIFY(open >= 0);
    QVERIFY(close >= 0);
    QCOMPARE(AshoreWindow::format(open, close), day.ashoreRange);
}

void TstAshoreWindow::theFixtureDisplayAllAboardMatchesItsHhmm()
{
    // K12 keeps the display allAboard as its own key, so nothing structural
    // stops a curator editing one and not the other. This is that check: the
    // Leave-by chrome and the ashore sentence name the same minute.
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(QStringLiteral(TP_FIXTURE_JSON)));
    const TripData day = fixture.data();
    QCOMPARE(day.allAboard,
             TimeDomain::formatShip12(TimeDomain::parseShipHhmm(day.allAboardHhmm)));
}

QTEST_MAIN(TstAshoreWindow)
#include "tst_ashore_window.moc"
