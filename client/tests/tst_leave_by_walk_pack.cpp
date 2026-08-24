// Brief 13 K11, C14. The walk-minutes pack and its loader: the seam between the
// curated JSON under client/assets/leaveby/ and the pure domain object every
// leave-by consumer reads its walk, taxi, contingency and buffer minutes from.
//
// What this seam has to prove:
//   K11  a partial entry is never a hit. A missing or unreadable taxi_min must
//        not resolve to a zero-minute taxi, because a zero would silently make
//        the leave-by later than the real one - the one direction that strands
//        a traveller. Same for a walk_min that is a string or negative.
//   C14  every port day the trip actually has resolves to an entry. The test
//        walks TP_FIXTURE_JSON through dayRowFrom rather than repeating the
//        nine names, so the pack cannot drift away from the itinerary.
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

QString shippedPackPath()
{
    return QDir(clientRoot()).filePath(
        QStringLiteral("assets/leaveby/walk_2026.08.1.json"));
}

QByteArray readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return QByteArray();
    return file.readAll();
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
    void theShippedPackDeclaresItselfAPlaceholder();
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
    void theCmakeResourcesNameThePack();
};

void TstLeaveByWalkPack::shippedBytesParseToTheCuratedHalifaxPair()
{
    const LeaveByWalkPack pack = LeaveByWalkPack::parse(readFile(shippedPackPath()));
    const WalkPackEntry halifax = pack.lookup(QStringLiteral("Halifax"));
    QVERIFY(halifax.hit);
    // K22 pins this pair: 990 - 18 - 15 = 957, which the engine paints "3:57".
    QCOMPARE(halifax.walkMin, 18);
    QCOMPARE(halifax.taxiMin, 8);
    QCOMPARE(halifax.portAgent, QString());
}

void TstLeaveByWalkPack::shippedBytesParseTheSecondCuratedPort()
{
    const LeaveByWalkPack pack = LeaveByWalkPack::parse(readFile(shippedPackPath()));
    const WalkPackEntry sydney = pack.lookup(QStringLiteral("Sydney NS"));
    QVERIFY(sydney.hit);
    QCOMPARE(sydney.walkMin, 20);
    QCOMPARE(sydney.taxiMin, 10);
}

void TstLeaveByWalkPack::shippedBytesCarryContingencyAndBuffer()
{
    const LeaveByWalkPack pack = LeaveByWalkPack::parse(readFile(shippedPackPath()));
    QCOMPARE(pack.contingencyWalkMin(), 0);
    QCOMPARE(pack.contingencyTaxiMin(), 5);
    QCOMPARE(pack.defaultBufferMin(), 15);
}

void TstLeaveByWalkPack::theShippedPackDeclaresItselfAPlaceholder()
{
    // The nine ports that ship today are hand estimates. `source` says so, in
    // the file, so nobody has to remember which half of the tree produced them
    // - and `basis` is empty on all nine INCLUDING Halifax, because "pinned by
    // the fixture" is a reason to trust a number, not provenance for it.
    const LeaveByWalkPack pack = LeaveByWalkPack::parse(readFile(shippedPackPath()));
    QCOMPARE(pack.source(), QStringLiteral("placeholder"));
    const QStringList ports{QStringLiteral("Halifax"),      QStringLiteral("Sydney NS"),
                            QStringLiteral("Ponta Delgada"), QStringLiteral("Madeira"),
                            QStringLiteral("Gibraltar"),    QStringLiteral("Motril"),
                            QStringLiteral("Melilla"),      QStringLiteral("Ibiza"),
                            QStringLiteral("Palma de Mallorca")};
    for (const QString &port : ports) {
        const WalkPackEntry entry = pack.lookup(port);
        QVERIFY2(entry.hit, qPrintable(port));
        QVERIFY2(entry.basis.isEmpty(), qPrintable(port + QStringLiteral(" claims a basis")));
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
    // 18 minutes off some other port.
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
    QCOMPARE(halifax.walkMin, 18);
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
    QCOMPARE(halifax.walkMin, 18);
    QCOMPARE(halifax.taxiMin, 8);
    QVERIFY(pack.lookup(QStringLiteral("Palma de Mallorca")).hit);
}

void TstLeaveByWalkPack::shippedIsParsedOnceAndStable()
{
    const LeaveByWalkPack &first = LeaveByWalkPack::shipped();
    const LeaveByWalkPack &second = LeaveByWalkPack::shipped();
    QCOMPARE(&first, &second);
    QCOMPARE(second.lookup(QStringLiteral("Halifax")).walkMin, 18);
}

void TstLeaveByWalkPack::qrcBytesEqualTheSourceTreeBytes()
{
    // R5: no ctest binary read a qml-module resource before this one. Comparing
    // the two byte streams makes a resource that never got built into the
    // module fail here, in one line, instead of surfacing as an empty pack.
    const QByteArray fromQrc = readFile(QStringLiteral(
        ":/qt/qml/TripPlanner/assets/leaveby/walk_2026.08.1.json"));
    QVERIFY2(!fromQrc.isEmpty(), "the pack is not in the qml module's RESOURCES");
    QCOMPARE(fromQrc, readFile(shippedPackPath()));
}

void TstLeaveByWalkPack::everyPortDayInTheFixtureResolves()
{
    // C14. The itinerary is the authority on which keys the pack needs, so the
    // nine names are read out of the fixture rather than repeated here.
    FixtureTrip trip(nullptr);
    QVERIFY(trip.load(QStringLiteral(TP_FIXTURE_JSON)));
    const LeaveByWalkPack &pack = LeaveByWalkPack::shipped();
    int ports = 0;
    for (const TripData &day : trip.days()) {
        const DayRow row = dayRowFrom(day);
        if (row.kind != QStringLiteral("port"))
            continue;
        ++ports;
        QVERIFY2(pack.lookup(row.portName).hit,
                 qPrintable(QStringLiteral("no walk-pack entry for ") + row.portName));
    }
    QCOMPARE(ports, 9);
}

void TstLeaveByWalkPack::theCmakeResourcesNameThePack()
{
    // Mirrors verify-ui.ps1's asset sweep: an asset on disk that no RESOURCES
    // line names ships as a file nobody can open.
    const QByteArray cmake =
        readFile(QDir(clientRoot()).filePath(QStringLiteral("CMakeLists.txt")));
    QVERIFY(!cmake.isEmpty());
    QVERIFY2(cmake.contains("assets/leaveby/walk_2026.08.1.json"),
             "the walk pack is not in qt_add_qml_module RESOURCES");
    QVERIFY2(cmake.contains("src/leaveby/LeaveByWalkPack.cpp"),
             "LeaveByWalkPack.cpp is not in TP_DOMAIN_SOURCES");
}

QTEST_MAIN(TstLeaveByWalkPack)
#include "tst_leave_by_walk_pack.moc"
