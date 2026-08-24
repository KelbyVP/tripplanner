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
    QFile source(QStringLiteral(TP_CLIENT_ROOT) + QLatin1Char('/') + relative);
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

/// Every .cpp/.h under client/src whose text contains `token`, as paths
/// relative to client/src, sorted. Guard A compares this against a named list.
QStringList sourcesContaining(const QString &token)
{
    const QString root = QStringLiteral(TP_CLIENT_ROOT) + QStringLiteral("/src");
    const QDir base(root);
    QStringList hits;
    QDirIterator it(root, {QStringLiteral("*.cpp"), QStringLiteral("*.h")},
                    QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        QFile file(it.next());
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
            continue;
        if (withoutComments(QString::fromUtf8(file.readAll())).contains(token))
            hits.append(base.relativeFilePath(file.fileName()));
    }
    hits.sort();
    return hits;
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

void TstAshoreWindow::ashoreWindowKeepsNoSecondBody()
{
    // Guard B. The h12 wrap and the hand parse exist in exactly one file, and
    // this is not it. A call site of the shared function is reuse; a second
    // body is the K22 defect one file over.
    const QString body =
        withoutComments(readSource(QStringLiteral("src/ashore/AshoreWindow.cpp")));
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
    const QString body = readSource(QStringLiteral("src/ashore/AshoreWindow.cpp"));
    QVERIFY(body.contains(QStringLiteral("TimeDomain::formatShip12")));
}

void TstAshoreWindow::ashoreWindowIsNotAQtObject()
{
    // Plane 4 purity. A UI type or a network type here would put the sentence
    // on the wrong side of the layering and would drag Qt6::Network into the
    // Domain library, which client/CMakeLists.txt fails the build over.
    const QString header =
        withoutComments(readSource(QStringLiteral("src/ashore/AshoreWindow.h")));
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
    for (const QString &relative : {QStringLiteral("src/ashore/AshoreWindow.h"),
                                    QStringLiteral("src/ashore/AshoreWindow.cpp")}) {
        const QString body = readSource(relative);
        QVERIFY(!body.isEmpty());
        for (const QChar ch : body)
            QVERIFY2(ch.unicode() < 128, qPrintable(relative));
    }
    QVERIFY(readSource(QStringLiteral("src/ashore/AshoreWindow.cpp"))
                .contains(QStringLiteral("0x2013")));
}

void TstAshoreWindow::parseCallSitesAreTheNamedOnes()
{
    // Guard A, complete. Two parse sites, one per path (fixture and
    // live/last-good), plus the diary's sort. A fifth is an unnamed one and
    // this fails on it.
    QCOMPARE(sourcesContaining(QStringLiteral("TimeDomain::parseShipHhmm")),
             QStringList({QStringLiteral("artwork/OccasionMapper.cpp"),
                          QStringLiteral("data/ITripRepository.h"),
                          QStringLiteral("fixture/DayTripRepository.cpp")}));
    QCOMPARE(sourcesContaining(QStringLiteral("TimeDomain::formatShip12")),
             QStringList({QStringLiteral("artwork/OccasionMapper.cpp"),
                          QStringLiteral("ashore/AshoreWindow.cpp")}));

    // Named explicitly because these three are the tempting places for a
    // fourth: the painter, and the two layers that carry the strings. None of
    // them parses or formats a clock - they copy, and the seam converts.
    for (const QString &relative : {QStringLiteral("TodayViewModel.cpp"),
                                    QStringLiteral("artwork/DayIdentityProject.cpp"),
                                    QStringLiteral("artwork/DayIdentityCache.cpp")}) {
        const QString body = withoutComments(readSource(QStringLiteral("src/") + relative));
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
