// Brief 13 K11, C14. The walk-minutes pack and its loader: the seam between the
// curated JSON under client/assets/leaveby/ and the pure domain object every
// leave-by consumer reads its walk, taxi, contingency and buffer minutes from.
//
// What this seam has to prove:
//   K11  a partial entry is never a hit. A missing or unreadable taxi_min must
//        not resolve to a zero-minute taxi, because a zero would silently make
//        the leave-by later than the real one - the one direction that strands
//        a traveller. Same for a walk_min that is a string or negative.
//   C14  every port day the trip actually has resolves to an entry, and to one
//        carrying a basis. The test walks TP_FIXTURE_JSON through dayRowFrom
//        and never counts the ports, so a tenth port call fails on its missing
//        row instead of passing a hard-coded nine.
//   R5   the qrc load works from a ctest binary. The bytes behind the qrc path
//        are compared to the bytes on disk, so a resource that never got built
//        into the module fails as "qrc bytes differ", not as a parse bug.
//   gate the RESOURCES entry in client/CMakeLists.txt is mirrored here, so a
//        dropped entry fails this binary as well as verify-ui's asset sweep.
//
// There is deliberately no pack twin under data/*/packs/ and no
// pb/pb_hooks/*_pack.js: a JS twin exists so a server-side hook can require()
// it, and no hook reads walk minutes. A twin would have a reader on neither
// side, which is the shape the server's C46 sweep exists to remove.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QString>
#include <QStringList>

#include "FixtureTrip.h"
#include "ITripRepository.h"
#include "LeaveByWalkPack.h"

namespace {

QString clientRoot()
{
    return QStringLiteral(TP_CLIENT_ROOT);
}

/// The manifest tools/export-walk-bundle.mjs writes, named the way
/// artwork_manifest.json and captions_manifest.json are named: the bundle
/// version lives INSIDE the file, not in its name, so a re-export overwrites
/// one path instead of leaving the previous curation on disk beside it.
QString shippedPackPath()
{
    return QDir(clientRoot()).filePath(
        QStringLiteral("assets/leaveby/walk_manifest.json"));
}

QByteArray readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return QByteArray();
    return file.readAll();
}

/// The manifest's own by_port key list. Read from the file rather than
/// restated, so the coverage cases below cannot drift behind a re-export that
/// added or renamed a port.
QStringList manifestPortNames()
{
    const QJsonObject root =
        QJsonDocument::fromJson(readFile(shippedPackPath())).object();
    return root.value(QLatin1String("by_port")).toObject().keys();
}

/// A one-entry pack body, so an error case changes exactly one field and the
/// rest of the document stays valid. Anything a case wants rejected has to be
/// rejected by the field it edited, not by a broken document.
QByteArray packWith(const char *entry)
{
    return QByteArray(
               "{\"pack_version\":\"test\",\"contingency\":{\"walk\":1,\"taxi\":2},"
               "\"default_buffer_min\":3,\"by_port\":{\"Halifax\":")
        + entry + "}}";
}

} // namespace

class TstLeaveByWalkPack : public QObject
{
    Q_OBJECT

private slots:
    // Seam: pack JSON -> LeaveByWalkPack. Expected.
    void shippedBytesParseToTheCuratedHalifaxPair();
    void shippedBytesParseTheSecondCuratedPort();
    void shippedBytesCarryContingencyAndBuffer();

    // Provenance: which half of the pipeline produced these minutes.
    void theShippedPackDeclaresItselfAPipelineExport();
    void aPipelineShapedManifestParsesWithABasis();
    void anAbsentSourceReadsEmpty();
    void aNonStringSourceReadsEmpty();
    void anAbsentBasisReadsEmpty();
    void aPartialEntryLeaksNoBasis();

    // Edge.
    void anEmptyPortNameMisses();
    void aWrongCasePortNameMisses();
    void aSeaDayTitleMisses();
    void anEntryWithoutTaxiMinutesMisses();

    // Error and boundary.
    void unparseableJsonIsAnEmptyPack();
    void aDocumentThatIsNotAnObjectIsAnEmptyPack();
    void noByPortKeyIsAnEmptyPack();
    void byPortThatIsNotAnObjectIsAnEmptyPack();
    void anEntryThatIsNotAnObjectIsRejected();
    void aStringWalkMinuteIsRejected();
    void aNegativeWalkMinuteIsRejected();
    void aNegativeTaxiMinuteIsRejected();
    void zeroMinutesAreAcceptedAsRealValues();
    void anAbsentContingencyBlockReadsZero();
    void aPortAgentIsCarriedWhenPresent();

    // load() - the file seam.
    void loadReadsTheSourceTreePack();
    void loadOfAMissingPathIsAnEmptyPack();
    void loadOfADirectoryIsAnEmptyPack();

    // shipped() - the qrc seam (R5).
    void shippedResolvesTheNinePorts();
    void shippedIsParsedOnceAndStable();
    void qrcBytesEqualTheSourceTreeBytes();

    // Cross-seam and gate mirror.
    void everyPortDayInTheFixtureResolves();
    void aPortAbsentFromThePackIsAMissNotAZeroWalk();
    void theFixtureTravelMetaAgreesWithThePackMinutes();
    void theCmakeResourcesNameThePack();
};

void TstLeaveByWalkPack::shippedBytesParseToTheCuratedHalifaxPair()
{
    const LeaveByWalkPack pack = LeaveByWalkPack::parse(readFile(shippedPackPath()));
    const WalkPackEntry halifax = pack.lookup(QStringLiteral("Halifax"));
    QVERIFY(halifax.hit);
    // K22 pins this pair: 990 - 17 - 15 = 958, which the engine paints "3:58".
    // 17 is the pipeline's answer (Pier 22 to Barrington at Spring Garden,
    // 0.98 km great-circle x 1.3 at 4.5 km/h), not the hand estimate of 18.
    QCOMPARE(halifax.walkMin, 17);
    QCOMPARE(halifax.taxiMin, 8);
    QCOMPARE(halifax.portAgent, QString());
}

void TstLeaveByWalkPack::shippedBytesParseTheSecondCuratedPort()
{
    const LeaveByWalkPack pack = LeaveByWalkPack::parse(readFile(shippedPackPath()));
    const WalkPackEntry sydney = pack.lookup(QStringLiteral("Sydney NS"));
    QVERIFY(sydney.hit);
    QCOMPARE(sydney.walkMin, 8);
    QCOMPARE(sydney.taxiMin, 6);
}

void TstLeaveByWalkPack::shippedBytesCarryContingencyAndBuffer()
{
    const LeaveByWalkPack pack = LeaveByWalkPack::parse(readFile(shippedPackPath()));
    QCOMPARE(pack.contingencyWalkMin(), 0);
    QCOMPARE(pack.contingencyTaxiMin(), 5);
    QCOMPARE(pack.defaultBufferMin(), 15);
}

void TstLeaveByWalkPack::theShippedPackDeclaresItselfAPipelineExport()
{
    // The nine ports that ship are pipeline output now: a provider derived
    // them, a person approved them, and every row names the route it measured.
    // The port list is read out of the manifest rather than restated, so a
    // tenth row cannot arrive with an empty basis and pass by not being listed.
    const LeaveByWalkPack pack = LeaveByWalkPack::parse(readFile(shippedPackPath()));
    QCOMPARE(pack.source(), QStringLiteral("pipeline"));
    const QStringList ports = manifestPortNames();
    QVERIFY2(!ports.isEmpty(), "the manifest ships no by_port rows at all");
    for (const QString &port : ports) {
        const WalkPackEntry entry = pack.lookup(port);
        QVERIFY2(entry.hit, qPrintable(port));
        QVERIFY2(!entry.basis.isEmpty(),
                 qPrintable(port + QStringLiteral(" ships with no basis; \"pinned by the "
                                                  "fixture\" is not provenance")));
    }
}

void TstLeaveByWalkPack::aPipelineShapedManifestParsesWithABasis()
{
    // The shape tools/export-walk-bundle-lib.mjs writes. The reader needs no
    // structural change for it: unknown keys are ignored, the root keys it
    // already reads are in the same places, and `basis` sits beside
    // `port_agent`.
    const LeaveByWalkPack pack = LeaveByWalkPack::parse(QByteArray(
        "{\"bundle_version\":\"2026.08.24.1\",\"method_version\":\"2026.08.1\","
        "\"source\":\"pipeline\",\"contingency\":{\"walk\":0,\"taxi\":5},"
        "\"default_buffer_min\":15,\"by_port\":{\"Palma de Mallorca\":{"
        "\"country\":\"Spain\",\"walk_min\":25,\"taxi_min\":10,\"port_agent\":\"\","
        "\"basis\":\"pier is 1.4 km from the Born along the seafront promenade\","
        "\"sha256\":\"abc123\",\"walk_id\":\"kq2f9ab\"}}}"));
    QCOMPARE(pack.source(), QStringLiteral("pipeline"));
    QCOMPARE(pack.defaultBufferMin(), 15);
    QCOMPARE(pack.contingencyTaxiMin(), 5);
    const WalkPackEntry entry = pack.lookup(QStringLiteral("Palma de Mallorca"));
    QVERIFY(entry.hit);
    QCOMPARE(entry.walkMin, 25);
    QCOMPARE(entry.taxiMin, 10);
    QCOMPARE(entry.basis,
             QStringLiteral("pier is 1.4 km from the Born along the seafront promenade"));
}

void TstLeaveByWalkPack::anAbsentSourceReadsEmpty()
{
    // A pack with no provenance claim is still a usable pack on the client -
    // the leave-by does not depend on knowing where the minutes came from.
    // Refusing it belongs to the gate (verify-ui.ps1 step 2d), which fails a
    // file claiming neither rather than letting it pass as either.
    const LeaveByWalkPack pack =
        LeaveByWalkPack::parse(packWith("{\"walk_min\":18,\"taxi_min\":8}"));
    QCOMPARE(pack.source(), QString());
    QVERIFY(pack.lookup(QStringLiteral("Halifax")).hit);
}

void TstLeaveByWalkPack::aNonStringSourceReadsEmpty()
{
    for (const char *value : {"7", "[\"pipeline\"]", "{\"a\":1}", "null", "true"}) {
        const LeaveByWalkPack pack = LeaveByWalkPack::parse(
            QByteArray("{\"source\":") + value
            + ",\"by_port\":{\"Halifax\":{\"walk_min\":18,\"taxi_min\":8}}}");
        QVERIFY2(pack.source().isEmpty(), value);
        QVERIFY2(pack.lookup(QStringLiteral("Halifax")).hit, value);
    }
}

void TstLeaveByWalkPack::anAbsentBasisReadsEmpty()
{
    const LeaveByWalkPack pack = LeaveByWalkPack::parse(
        packWith("{\"walk_min\":18,\"taxi_min\":8,\"basis\":42}"));
    const WalkPackEntry entry = pack.lookup(QStringLiteral("Halifax"));
    QVERIFY(entry.hit);
    // A non-string basis is not a sentence. The minutes still stand: the basis
    // is provenance, not part of the arithmetic.
    QCOMPARE(entry.basis, QString());
}

void TstLeaveByWalkPack::aPartialEntryLeaksNoBasis()
{
    // K11 again, with the new field: a dropped entry must not hand back a basis
    // sentence attached to zero minutes, which would read as a real answer.
    const LeaveByWalkPack pack = LeaveByWalkPack::parse(packWith(
        "{\"walk_min\":18,\"basis\":\"pier road to the town centre\"}"));
    const WalkPackEntry miss = pack.lookup(QStringLiteral("Halifax"));
    QVERIFY(!miss.hit);
    QCOMPARE(miss.basis, QString());
    QCOMPARE(miss.walkMin, 0);
}

void TstLeaveByWalkPack::anEmptyPortNameMisses()
{
    const LeaveByWalkPack pack = LeaveByWalkPack::parse(readFile(shippedPackPath()));
    const WalkPackEntry miss = pack.lookup(QString());
    QVERIFY(!miss.hit);
    // A miss is all-zero, so a caller that ignores `hit` cannot read a walk of
    // 17 minutes off some other port.
    QCOMPARE(miss.walkMin, 0);
    QCOMPARE(miss.taxiMin, 0);
    QCOMPARE(miss.portAgent, QString());
}

void TstLeaveByWalkPack::aWrongCasePortNameMisses()
{
    // The key is the server's days.port_name, verbatim. A case-insensitive
    // lookup would quietly accept a name no repository ever produces.
    const LeaveByWalkPack pack = LeaveByWalkPack::parse(readFile(shippedPackPath()));
    QVERIFY(!pack.lookup(QStringLiteral("halifax")).hit);
}

void TstLeaveByWalkPack::aSeaDayTitleMisses()
{
    const LeaveByWalkPack pack = LeaveByWalkPack::parse(readFile(shippedPackPath()));
    QVERIFY(!pack.lookup(QStringLiteral("Atlantic")).hit);
    QVERIFY(!pack.lookup(QStringLiteral("Atlantic crossing")).hit);
}

void TstLeaveByWalkPack::anEntryWithoutTaxiMinutesMisses()
{
    const LeaveByWalkPack pack =
        LeaveByWalkPack::parse(packWith("{\"walk_min\":18}"));
    // K11: never a partial hit. A missing taxi is not a free taxi.
    QVERIFY(!pack.lookup(QStringLiteral("Halifax")).hit);
    QCOMPARE(pack.lookup(QStringLiteral("Halifax")).walkMin, 0);
}

void TstLeaveByWalkPack::unparseableJsonIsAnEmptyPack()
{
    const LeaveByWalkPack pack = LeaveByWalkPack::parse(QByteArray("{ not json"));
    QVERIFY(!pack.lookup(QStringLiteral("Halifax")).hit);
    QCOMPARE(pack.contingencyWalkMin(), 0);
    QCOMPARE(pack.contingencyTaxiMin(), 0);
    QCOMPARE(pack.defaultBufferMin(), 0);
}

void TstLeaveByWalkPack::aDocumentThatIsNotAnObjectIsAnEmptyPack()
{
    const LeaveByWalkPack pack = LeaveByWalkPack::parse(QByteArray("[1,2,3]"));
    QVERIFY(!pack.lookup(QStringLiteral("Halifax")).hit);
    QCOMPARE(pack.defaultBufferMin(), 0);
}

void TstLeaveByWalkPack::noByPortKeyIsAnEmptyPack()
{
    const LeaveByWalkPack pack = LeaveByWalkPack::parse(QByteArray("{}"));
    QVERIFY(!pack.lookup(QStringLiteral("Halifax")).hit);
    QCOMPARE(pack.defaultBufferMin(), 0);
}

void TstLeaveByWalkPack::byPortThatIsNotAnObjectIsAnEmptyPack()
{
    const LeaveByWalkPack pack = LeaveByWalkPack::parse(
        QByteArray("{\"default_buffer_min\":15,\"by_port\":[]}"));
    QVERIFY(!pack.lookup(QStringLiteral("Halifax")).hit);
    // The rest of the document still parses: only the port table is lost.
    QCOMPARE(pack.defaultBufferMin(), 15);
}

void TstLeaveByWalkPack::anEntryThatIsNotAnObjectIsRejected()
{
    const LeaveByWalkPack pack = LeaveByWalkPack::parse(packWith("18"));
    QVERIFY(!pack.lookup(QStringLiteral("Halifax")).hit);
}

void TstLeaveByWalkPack::aStringWalkMinuteIsRejected()
{
    const LeaveByWalkPack pack =
        LeaveByWalkPack::parse(packWith("{\"walk_min\":\"18\",\"taxi_min\":8}"));
    QVERIFY(!pack.lookup(QStringLiteral("Halifax")).hit);
}

void TstLeaveByWalkPack::aNegativeWalkMinuteIsRejected()
{
    const LeaveByWalkPack pack =
        LeaveByWalkPack::parse(packWith("{\"walk_min\":-1,\"taxi_min\":8}"));
    QVERIFY(!pack.lookup(QStringLiteral("Halifax")).hit);
}

void TstLeaveByWalkPack::aNegativeTaxiMinuteIsRejected()
{
    const LeaveByWalkPack pack =
        LeaveByWalkPack::parse(packWith("{\"walk_min\":18,\"taxi_min\":-1}"));
    QVERIFY(!pack.lookup(QStringLiteral("Halifax")).hit);
}

void TstLeaveByWalkPack::zeroMinutesAreAcceptedAsRealValues()
{
    // Zero is the boundary on the accepting side: a berth at the gangway is a
    // legal curation, and it must not read as an absent value.
    const LeaveByWalkPack pack =
        LeaveByWalkPack::parse(packWith("{\"walk_min\":0,\"taxi_min\":0}"));
    const WalkPackEntry entry = pack.lookup(QStringLiteral("Halifax"));
    QVERIFY(entry.hit);
    QCOMPARE(entry.walkMin, 0);
    QCOMPARE(entry.taxiMin, 0);
}

void TstLeaveByWalkPack::anAbsentContingencyBlockReadsZero()
{
    const LeaveByWalkPack pack = LeaveByWalkPack::parse(
        QByteArray("{\"by_port\":{},\"default_buffer_min\":\"15\"}"));
    QCOMPARE(pack.contingencyWalkMin(), 0);
    QCOMPARE(pack.contingencyTaxiMin(), 0);
    // A non-numeric buffer is not a buffer.
    QCOMPARE(pack.defaultBufferMin(), 0);
}

void TstLeaveByWalkPack::aPortAgentIsCarriedWhenPresent()
{
    const LeaveByWalkPack pack = LeaveByWalkPack::parse(
        packWith("{\"walk_min\":18,\"taxi_min\":8,\"port_agent\":\"+1 902 555 0100\"}"));
    const WalkPackEntry entry = pack.lookup(QStringLiteral("Halifax"));
    QVERIFY(entry.hit);
    QCOMPARE(entry.portAgent, QStringLiteral("+1 902 555 0100"));
}

void TstLeaveByWalkPack::loadReadsTheSourceTreePack()
{
    const LeaveByWalkPack pack = LeaveByWalkPack::load(shippedPackPath());
    const WalkPackEntry halifax = pack.lookup(QStringLiteral("Halifax"));
    QVERIFY(halifax.hit);
    QCOMPARE(halifax.walkMin, 17);
}

void TstLeaveByWalkPack::loadOfAMissingPathIsAnEmptyPack()
{
    const LeaveByWalkPack pack = LeaveByWalkPack::load(
        QDir(QDir::tempPath()).filePath(QStringLiteral("tp-no-such-walk-pack.json")));
    QVERIFY(!pack.lookup(QStringLiteral("Halifax")).hit);
    QCOMPARE(pack.defaultBufferMin(), 0);
}

void TstLeaveByWalkPack::loadOfADirectoryIsAnEmptyPack()
{
    // An open that succeeds and a read that yields nothing usable is still a
    // miss, never a throw.
    const LeaveByWalkPack pack = LeaveByWalkPack::load(clientRoot());
    QVERIFY(!pack.lookup(QStringLiteral("Halifax")).hit);
}

void TstLeaveByWalkPack::shippedResolvesTheNinePorts()
{
    const LeaveByWalkPack &pack = LeaveByWalkPack::shipped();
    QCOMPARE(pack.defaultBufferMin(), 15);
    QCOMPARE(pack.contingencyTaxiMin(), 5);
    const WalkPackEntry halifax = pack.lookup(QStringLiteral("Halifax"));
    QVERIFY2(halifax.hit, "the qrc pack did not parse - is it in RESOURCES?");
    QCOMPARE(halifax.walkMin, 17);
    QCOMPARE(halifax.taxiMin, 8);
    QVERIFY(pack.lookup(QStringLiteral("Palma de Mallorca")).hit);
}

void TstLeaveByWalkPack::shippedIsParsedOnceAndStable()
{
    const LeaveByWalkPack &first = LeaveByWalkPack::shipped();
    const LeaveByWalkPack &second = LeaveByWalkPack::shipped();
    QCOMPARE(&first, &second);
    QCOMPARE(second.lookup(QStringLiteral("Halifax")).walkMin, 17);
}

void TstLeaveByWalkPack::qrcBytesEqualTheSourceTreeBytes()
{
    // R5: no ctest binary read a qml-module resource before this one. Comparing
    // the two byte streams makes a resource that never got built into the
    // module fail here, in one line, instead of surfacing as an empty pack.
    const QByteArray fromQrc = readFile(QStringLiteral(
        ":/qt/qml/TripPlanner/assets/leaveby/walk_manifest.json"));
    QVERIFY2(!fromQrc.isEmpty(), "the pack is not in the qml module's RESOURCES");
    QCOMPARE(fromQrc, readFile(shippedPackPath()));
}

void TstLeaveByWalkPack::everyPortDayInTheFixtureResolves()
{
    // C14, and the client half of the coverage assertion that
    // client/tools/walk_pack_check.ps1 makes over the shipped manifest: every
    // port call the trip actually has must resolve, and must resolve to a row
    // that says where its minutes came from.
    //
    // The port set is read out of the itinerary, never counted here. A tenth
    // port call added to the fixture makes this case fail on the missing row
    // rather than pass because a hard-coded nine still matched.
    FixtureTrip trip(nullptr);
    QVERIFY(trip.load(QStringLiteral(TP_FIXTURE_JSON)));
    const LeaveByWalkPack &pack = LeaveByWalkPack::shipped();
    QCOMPARE(pack.source(), QStringLiteral("pipeline"));
    int ports = 0;
    for (const TripData &day : trip.days()) {
        const DayRow row = dayRowFrom(day);
        if (row.kind != QStringLiteral("port"))
            continue;
        ++ports;
        const WalkPackEntry entry = pack.lookup(row.portName);
        QVERIFY2(entry.hit,
                 qPrintable(QStringLiteral("no walk-pack entry for ") + row.portName));
        QVERIFY2(!entry.basis.isEmpty(),
                 qPrintable(row.portName + QStringLiteral(" resolves with no basis")));
    }
    // Not a count of nine - only proof the loop was not vacuous. A fixture that
    // lost its port days would otherwise let an empty manifest pass.
    QVERIFY2(ports > 0, "the fixture has no port days, so the sweep proved nothing");
}

void TstLeaveByWalkPack::aPortAbsentFromThePackIsAMissNotAZeroWalk()
{
    // The discriminating case for K11. A zero-minute entry is a legal curation
    // (a berth at the gangway), so `hit` is the ONLY thing separating "we
    // measured it and it is nothing" from "we have never measured this port".
    // A caller that read walkMin alone could not tell them apart, and the
    // second one, painted as a leave-by, strands a traveller.
    const LeaveByWalkPack &shipped = LeaveByWalkPack::shipped();
    const WalkPackEntry absent = shipped.lookup(QStringLiteral("Reykjavik"));
    QVERIFY2(!absent.hit, "a port the manifest never named answered as a hit");
    QCOMPARE(absent.walkMin, 0);
    QCOMPARE(absent.taxiMin, 0);
    QCOMPARE(absent.basis, QString());

    const WalkPackEntry gangway = LeaveByWalkPack::parse(
                                      packWith("{\"walk_min\":0,\"taxi_min\":0}"))
                                      .lookup(QStringLiteral("Halifax"));
    QVERIFY2(gangway.hit, "a measured zero must stay a hit");
    QCOMPARE(gangway.walkMin, absent.walkMin);
    // Same minutes, opposite meaning. `hit` is what carries the difference.
    QVERIFY(gangway.hit != absent.hit);
}

void TstLeaveByWalkPack::theFixtureTravelMetaAgreesWithThePackMinutes()
{
    // The one structural tie between the design fixture's authored look-lock
    // string and the pipeline's answer. escape_day6.json paints "N min walk +
    // buffer" under look-lock while the live path takes its N from this pack;
    // before this case the two could differ and no gate would notice, which is
    // exactly how "18 min walk" outlived a 17-minute measurement.
    FixtureTrip trip(nullptr);
    QVERIFY(trip.load(QStringLiteral(TP_FIXTURE_JSON)));
    const LeaveByWalkPack &pack = LeaveByWalkPack::shipped();
    const QRegularExpression walkMeta(QStringLiteral("^(\\d+) min walk"));
    int checked = 0;
    for (const TripData &day : trip.days()) {
        const QRegularExpressionMatch match = walkMeta.match(day.travelMeta);
        if (!match.hasMatch())
            continue;
        const DayRow row = dayRowFrom(day);
        const WalkPackEntry entry = pack.lookup(row.portName);
        QVERIFY2(entry.hit, qPrintable(row.portName
                                       + QStringLiteral(" is painted with a walk the pack "
                                                        "has no row for")));
        QCOMPARE(match.captured(1).toInt(), entry.walkMin);
        ++checked;
    }
    QVERIFY2(checked > 0, "no fixture day paints a walk, so the tie proved nothing");
}

void TstLeaveByWalkPack::theCmakeResourcesNameThePack()
{
    // Mirrors verify-ui.ps1's asset sweep: an asset on disk that no RESOURCES
    // line names ships as a file nobody can open.
    const QByteArray cmake =
        readFile(QDir(clientRoot()).filePath(QStringLiteral("CMakeLists.txt")));
    QVERIFY(!cmake.isEmpty());
    QVERIFY2(cmake.contains("assets/leaveby/walk_manifest.json"),
             "the walk manifest is not in qt_add_qml_module RESOURCES");
    QVERIFY2(!cmake.contains("assets/leaveby/walk_2026.08.1.json"),
             "the retired placeholder pack is still named in RESOURCES");
    QVERIFY2(cmake.contains("src/leaveby/LeaveByWalkPack.cpp"),
             "LeaveByWalkPack.cpp is not in TP_DOMAIN_SOURCES");
}

QTEST_MAIN(TstLeaveByWalkPack)
#include "tst_leave_by_walk_pack.moc"
