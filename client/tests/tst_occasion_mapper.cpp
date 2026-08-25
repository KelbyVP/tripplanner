// Brief 11 seam 1: the pure occasion mapper. No transport, no file, no clock.
// Every case calls OccasionMapper directly with server-shaped drafts or items.
//
// What this seam has to prove, beyond "the fields land in the right slots":
//   K10  no display field is a constant. `critical` is DERIVED, `eyebrow` and
//        `detail` are COPIED, and the mapper writes neither a `false` nor a
//        canned sentence of its own.
//   K11  Brief 05 K13 order, the same order timeline_lib.sortOccasions gives.
//   K12  the display time is formatted from `start`, and the raw `start` stays
//        on the row because the artwork subject key is built from it.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>

#include "OccasionMapper.h"
#include "TripData.h"

using namespace OccasionMapper;

namespace {

const QString kDay = QStringLiteral("day-h");

/// The all-aboard time `ashoreDefFor` seeds on every Escape port day, and the
/// end of the Brief 05 return-to-ship window. K10's discriminator.
const QString kAllAboard = QStringLiteral("16:30");

/// One server row as the K10 pin table writes it.
OccasionDraft draft(const QString &id, const QString &start, const QString &label,
                    const QString &kind, const QString &dressCode,
                    const QString &end = QString())
{
    OccasionDraft d;
    d.id = id;
    d.dayId = kDay;
    d.kind = kind;
    d.label = label;
    d.start = start;
    d.end = end;
    d.dressCode = dressCode;
    return d;
}

/// The Brief 05 port template, in the arbitrary order a list reply may hold,
/// with the seeded windows: the two `transit` rows differ only by their end.
QVector<OccasionDraft> portTemplate()
{
    QVector<OccasionDraft> rows;
    rows.append(draft(QStringLiteral("o-dinner"), QStringLiteral("18:30"),
                      QStringLiteral("Dinner onboard"), QStringLiteral("dinner"),
                      QStringLiteral("smart casual"), QStringLiteral("21:00")));
    rows.append(draft(QStringLiteral("o-return"), QStringLiteral("15:00"),
                      QStringLiteral("Return to ship"), QStringLiteral("transit"),
                      QStringLiteral("casual"), QStringLiteral("16:30")));
    rows.append(draft(QStringLiteral("o-ashore"), QStringLiteral("08:00"),
                      QStringLiteral("Ashore / tender"), QStringLiteral("transit"),
                      QStringLiteral("casual"), QStringLiteral("09:00")));
    rows.append(draft(QStringLiteral("o-show"), QStringLiteral("20:30"),
                      QStringLiteral("Evening entertainment"), QStringLiteral("show"),
                      QStringLiteral("smart casual")));
    rows.append(draft(QStringLiteral("o-excursion"), QStringLiteral("09:00"),
                      QStringLiteral("Port time / excursion"), QStringLiteral("excursion"),
                      QStringLiteral("active / sportswear"), QStringLiteral("14:00")));
    rows.append(draft(QStringLiteral("o-lunch"), QStringLiteral("13:00"),
                      QStringLiteral("Lunch ashore"), QStringLiteral("lunch"),
                      QStringLiteral("casual"), QStringLiteral("14:30")));
    return rows;
}

/// The same template as the wire delivers it on a seeded port day: every row
/// carries the day's `all_aboard`, because the value is day-level, not row-level.
QVector<OccasionDraft> seededPortTemplate(const QString &allAboard = kAllAboard)
{
    QVector<OccasionDraft> rows = portTemplate();
    for (OccasionDraft &row : rows)
        row.allAboard = allAboard;
    return rows;
}

QHash<QString, Occasion> byIdOf(const QVector<Occasion> &rows)
{
    QHash<QString, Occasion> out;
    for (const Occasion &row : rows)
        out.insert(row.id, row);
    return out;
}

int criticalCount(const QVector<Occasion> &rows)
{
    int count = 0;
    for (const Occasion &row : rows) {
        if (row.critical)
            ++count;
    }
    return count;
}

/// The Brief 05 sea template: pool, dinner, show. No transit row anywhere.
QVector<OccasionDraft> seaTemplate()
{
    QVector<OccasionDraft> rows;
    rows.append(draft(QStringLiteral("s-pool"), QStringLiteral("10:00"),
                      QStringLiteral("Pool / open deck"), QStringLiteral("pool"),
                      QStringLiteral("casual")));
    rows.append(draft(QStringLiteral("s-dinner"), QStringLiteral("18:30"),
                      QStringLiteral("Dinner onboard"), QStringLiteral("dinner"),
                      QStringLiteral("evening")));
    rows.append(draft(QStringLiteral("s-show"), QStringLiteral("20:30"),
                      QStringLiteral("Evening entertainment"), QStringLiteral("show"),
                      QStringLiteral("evening")));
    return rows;
}

QJsonObject item(const QString &id, const QString &day, const QString &start,
                 const QString &label, const QString &kind, const QString &dressCode)
{
    QJsonObject o;
    o.insert(QStringLiteral("id"), id);
    o.insert(QStringLiteral("day"), day);
    o.insert(QStringLiteral("start"), start);
    o.insert(QStringLiteral("label"), label);
    o.insert(QStringLiteral("kind"), kind);
    o.insert(QStringLiteral("dress_code"), dressCode);
    return o;
}

/// Names in painted order, so a sort case reads as one line.
QStringList namesOf(const QVector<Occasion> &rows)
{
    QStringList out;
    for (const Occasion &row : rows)
        out.append(row.name);
    return out;
}

} // namespace

class TstOccasionMapper : public QObject
{
    Q_OBJECT

private slots:
    // K12 - the display time
    void formatsShipTimeAcrossTheDay();
    void formatsNothingFromAnUnusableStart();
    void shipTimeMinutesAcceptsOnlyPaddedHhMm();

    // K10 - the field map
    void portTemplateMapsEveryRole();
    void pinTableRowsMapExactly();
    void emptyLabelFallsBackToKind();
    void visibleDayIdWinsOverTheItemDay();
    void itemDayIsKeptWhenNoVisibleDayIsGiven();
    void unpaddedStartYieldsNoTimeAndKeepsTheRawValue();
    void hourTwentyFourYieldsNoTimeAndKeepsTheRawValue();
    void eyebrowAndDetailAreCopiedVerbatim();
    void absentEyebrowAndDetailStayEmpty();
    void liveRowsCarryNoArtworkKey();

    // K10 - critical is derived, never written
    void onlyTheReturnToShipRowIsCriticalOnASeededPortDay();
    void aPortDayWithNoAllAboardPaintsNothingRed();
    void returnToShipRowIsCriticalOnAPortDay();
    void allAboardEndMakesATransitRowCritical();
    void allAboardMatchesOnUnpaddedTextToo();
    void allAboardAloneIsNotEnoughWithoutTheKind();
    void emptyAllAboardMarksNothingCritical();
    void seaDayHasNoCriticalRow();

    // K11 / Brief 05 K13 - the order
    void sortsByStartThenEmptyThenLabelThenId();
    void overlappingRowsAreBothKeptInStartOrder();
    void emptyDraftsMapToAnEmptyList();

    // mapOccasionItems
    void itemsMapThroughTheSameRules();
    void itemsCarryTheDaysAllAboardIntoTheRule();
    void nonObjectItemsAreSkipped();
    void missingItemKeysMapToEmptyStrings();
};

void TstOccasionMapper::formatsShipTimeAcrossTheDay()
{
    QCOMPARE(formatShipTime(QStringLiteral("07:30")), QStringLiteral("7:30 AM"));
    QCOMPARE(formatShipTime(QStringLiteral("18:30")), QStringLiteral("6:30 PM"));
    QCOMPARE(formatShipTime(QStringLiteral("00:00")), QStringLiteral("12:00 AM"));
    QCOMPARE(formatShipTime(QStringLiteral("12:00")), QStringLiteral("12:00 PM"));
    QCOMPARE(formatShipTime(QStringLiteral("00:05")), QStringLiteral("12:05 AM"));
    QCOMPARE(formatShipTime(QStringLiteral("23:59")), QStringLiteral("11:59 PM"));
    QCOMPARE(formatShipTime(QStringLiteral("13:00")), QStringLiteral("1:00 PM"));
}

void TstOccasionMapper::formatsNothingFromAnUnusableStart()
{
    QVERIFY(formatShipTime(QString()).isEmpty());
    QVERIFY(formatShipTime(QStringLiteral("")).isEmpty());
    QVERIFY(formatShipTime(QStringLiteral("9:00")).isEmpty());   // Brief 05 K12
    QVERIFY(formatShipTime(QStringLiteral("24:00")).isEmpty());
    QVERIFY(formatShipTime(QStringLiteral("08:60")).isEmpty());
    QVERIFY(formatShipTime(QStringLiteral("noon")).isEmpty());
    QVERIFY(formatShipTime(QStringLiteral("08:00:00")).isEmpty());
}

void TstOccasionMapper::shipTimeMinutesAcceptsOnlyPaddedHhMm()
{
    QCOMPARE(shipTimeMinutes(QStringLiteral("00:00")), 0);
    QCOMPARE(shipTimeMinutes(QStringLiteral("08:00")), 480);
    QCOMPARE(shipTimeMinutes(QStringLiteral("23:59")), 1439);
    QCOMPARE(shipTimeMinutes(QStringLiteral(" 15:00 ")), 900); // trimmed, then parsed
    QCOMPARE(shipTimeMinutes(QStringLiteral("9:00")), -1);
    QCOMPARE(shipTimeMinutes(QStringLiteral("24:00")), -1);
    QCOMPARE(shipTimeMinutes(QStringLiteral("08:60")), -1);
    QCOMPARE(shipTimeMinutes(QString()), -1);
    QCOMPARE(shipTimeMinutes(QStringLiteral("aa:bb")), -1);
    QCOMPARE(shipTimeMinutes(QStringLiteral("08-00")), -1); // right length, wrong shape
}

void TstOccasionMapper::portTemplateMapsEveryRole()
{
    const QVector<Occasion> rows = mapOccasions(portTemplate());
    QCOMPARE(rows.size(), 6);
    QCOMPARE(namesOf(rows),
             (QStringList{QStringLiteral("Ashore / tender"), QStringLiteral("Port time / excursion"),
                          QStringLiteral("Lunch ashore"), QStringLiteral("Return to ship"),
                          QStringLiteral("Dinner onboard"),
                          QStringLiteral("Evening entertainment")}));

    const Occasion &first = rows.at(0);
    QCOMPARE(first.id, QStringLiteral("o-ashore"));
    QCOMPARE(first.dayId, kDay);
    QCOMPARE(first.start, QStringLiteral("08:00")); // raw, for the artwork key
    QCOMPARE(first.time, QStringLiteral("8:00 AM"));
    QCOMPARE(first.clock, QStringLiteral("8:00"));
    QCOMPARE(first.meridiem, QStringLiteral("am"));
    QCOMPARE(first.note, QStringLiteral("casual")); // note IS dress_code (K10)
    QCOMPARE(first.kind, QStringLiteral("transit"));

    const Occasion &dinner = rows.at(4);
    QCOMPARE(dinner.time, QStringLiteral("6:30 PM"));
    QCOMPARE(dinner.meridiem, QStringLiteral("pm"));
    QCOMPARE(dinner.note, QStringLiteral("smart casual"));
}

void TstOccasionMapper::pinTableRowsMapExactly()
{
    QVector<OccasionDraft> rows;
    rows.append(draft(QStringLiteral("o1"), QStringLiteral("08:00"),
                      QStringLiteral("Ashore / tender"), QStringLiteral("transit"),
                      QStringLiteral("casual")));
    rows.append(draft(QStringLiteral("o2"), QStringLiteral("18:30"), QString(),
                      QStringLiteral("dinner"), QStringLiteral("smart casual")));
    rows.append(draft(QStringLiteral("o3"), QString(), QStringLiteral("Pool / open deck"),
                      QStringLiteral("pool"), QStringLiteral("casual")));
    rows.append(draft(QStringLiteral("o4"), QStringLiteral("9:00"), QStringLiteral("Bad"),
                      QStringLiteral("other"), QString()));
    rows.append(draft(QStringLiteral("o5"), QStringLiteral("24:00"), QStringLiteral("Bad"),
                      QStringLiteral("other"), QString()));

    const QVector<Occasion> mapped = mapOccasions(rows);
    QCOMPARE(mapped.size(), 5);

    QHash<QString, Occasion> byId;
    for (const Occasion &row : mapped)
        byId.insert(row.id, row);

    QCOMPARE(byId.value(QStringLiteral("o1")).time, QStringLiteral("8:00 AM"));
    QCOMPARE(byId.value(QStringLiteral("o1")).name, QStringLiteral("Ashore / tender"));
    QCOMPARE(byId.value(QStringLiteral("o1")).note, QStringLiteral("casual"));
    QCOMPARE(byId.value(QStringLiteral("o1")).start, QStringLiteral("08:00"));

    QCOMPARE(byId.value(QStringLiteral("o2")).time, QStringLiteral("6:30 PM"));
    QCOMPARE(byId.value(QStringLiteral("o2")).name, QStringLiteral("dinner"));
    QCOMPARE(byId.value(QStringLiteral("o2")).note, QStringLiteral("smart casual"));

    QVERIFY(byId.value(QStringLiteral("o3")).time.isEmpty());
    QCOMPARE(byId.value(QStringLiteral("o3")).name, QStringLiteral("Pool / open deck"));
    QVERIFY(byId.value(QStringLiteral("o3")).start.isEmpty());

    QVERIFY(byId.value(QStringLiteral("o4")).time.isEmpty());
    QCOMPARE(byId.value(QStringLiteral("o4")).start, QStringLiteral("9:00"));
    QVERIFY(byId.value(QStringLiteral("o4")).note.isEmpty());

    QVERIFY(byId.value(QStringLiteral("o5")).time.isEmpty());
    QCOMPARE(byId.value(QStringLiteral("o5")).start, QStringLiteral("24:00"));

    for (const Occasion &row : mapped)
        QCOMPARE(row.dayId, kDay);
}

void TstOccasionMapper::emptyLabelFallsBackToKind()
{
    QVector<OccasionDraft> rows;
    rows.append(draft(QStringLiteral("o2"), QStringLiteral("18:30"), QStringLiteral("   "),
                      QStringLiteral("dinner"), QStringLiteral("smart casual")));
    const QVector<Occasion> mapped = mapOccasions(rows);
    QCOMPARE(mapped.size(), 1);
    QCOMPARE(mapped.at(0).name, QStringLiteral("dinner"));
}

void TstOccasionMapper::visibleDayIdWinsOverTheItemDay()
{
    QJsonArray items;
    items.append(item(QStringLiteral("o1"), QStringLiteral("day-old"), QStringLiteral("08:00"),
                      QStringLiteral("Ashore / tender"), QStringLiteral("transit"),
                      QStringLiteral("casual")));
    items.append(item(QStringLiteral("o2"), QStringLiteral("day-old"), QStringLiteral("18:30"),
                      QStringLiteral("Dinner onboard"), QStringLiteral("dinner"),
                      QStringLiteral("smart casual")));
    const QVector<Occasion> mapped = mapOccasionItems(items, kDay, kAllAboard);
    QCOMPARE(mapped.size(), 2);
    for (const Occasion &row : mapped)
        QCOMPARE(row.dayId, kDay);
}

void TstOccasionMapper::itemDayIsKeptWhenNoVisibleDayIsGiven()
{
    QJsonArray items;
    items.append(item(QStringLiteral("o1"), QStringLiteral("day-old"), QStringLiteral("08:00"),
                      QStringLiteral("Ashore / tender"), QStringLiteral("transit"),
                      QStringLiteral("casual")));
    const QVector<Occasion> mapped = mapOccasionItems(items, QString(), kAllAboard);
    QCOMPARE(mapped.size(), 1);
    QCOMPARE(mapped.at(0).dayId, QStringLiteral("day-old"));
}

void TstOccasionMapper::unpaddedStartYieldsNoTimeAndKeepsTheRawValue()
{
    QVector<OccasionDraft> rows;
    rows.append(draft(QStringLiteral("o4"), QStringLiteral("9:00"), QStringLiteral("Bad"),
                      QStringLiteral("other"), QString()));
    const Occasion row = mapOccasions(rows).at(0);
    QVERIFY(row.time.isEmpty());
    QVERIFY(row.clock.isEmpty());
    QVERIFY(row.meridiem.isEmpty());
    QCOMPARE(row.start, QStringLiteral("9:00"));
}

void TstOccasionMapper::hourTwentyFourYieldsNoTimeAndKeepsTheRawValue()
{
    QVector<OccasionDraft> rows;
    rows.append(draft(QStringLiteral("o5"), QStringLiteral("24:00"), QStringLiteral("Bad"),
                      QStringLiteral("other"), QString()));
    const Occasion row = mapOccasions(rows).at(0);
    QVERIFY(row.time.isEmpty());
    QCOMPARE(row.start, QStringLiteral("24:00"));
}

void TstOccasionMapper::eyebrowAndDetailAreCopiedVerbatim()
{
    // K9 columns, K10 rule: copied, never composed and never replaced.
    OccasionDraft d = draft(QStringLiteral("o-return"), QStringLiteral("15:00"),
                            QStringLiteral("Return to ship"), QStringLiteral("transit"),
                            QStringLiteral("casual"));
    d.eyebrow = QStringLiteral("DON'T MISS THE BOAT");
    d.detail = QStringLiteral("Be back at the pier before all aboard.");
    const Occasion row = mapOccasions({d}).at(0);
    QCOMPARE(row.eyebrow, QStringLiteral("DON'T MISS THE BOAT"));
    QCOMPARE(row.detail, QStringLiteral("Be back at the pier before all aboard."));
}

void TstOccasionMapper::absentEyebrowAndDetailStayEmpty()
{
    // The sheet then falls back to note (dress_code). No canned sentence here.
    const QVector<Occasion> rows = mapOccasions(portTemplate());
    for (const Occasion &row : rows) {
        QVERIFY2(row.eyebrow.isEmpty(), qPrintable(row.name));
        QVERIFY2(row.detail.isEmpty(), qPrintable(row.name));
    }
}

void TstOccasionMapper::liveRowsCarryNoArtworkKey()
{
    // Stage 4 keys a live row from id / dayId / start / name, never a fixture key.
    for (const Occasion &row : mapOccasions(portTemplate()))
        QVERIFY(row.artworkKey.isEmpty());
}

void TstOccasionMapper::onlyTheReturnToShipRowIsCriticalOnASeededPortDay()
{
    // K10, the whole rule in one case. Brief 05 gives BOTH the ashore row and
    // the return row kind `transit`, so kind alone cannot pick the gangway
    // close - it paints two red rows, which is one red row too many. The day's
    // all_aboard is the discriminator, and it matches the return row's END
    // (15:00-16:30), never its start.
    const QVector<Occasion> rows = mapOccasions(seededPortTemplate());
    QCOMPARE(rows.size(), 6);
    QCOMPARE(criticalCount(rows), 1);
    const QHash<QString, Occasion> byId = byIdOf(rows);
    QVERIFY(byId.value(QStringLiteral("o-return")).critical);
    // Same kind, different end. This is the assertion the old rule got wrong.
    QVERIFY(!byId.value(QStringLiteral("o-ashore")).critical);
    QVERIFY(!byId.value(QStringLiteral("o-excursion")).critical);
    QVERIFY(!byId.value(QStringLiteral("o-lunch")).critical);
    QVERIFY(!byId.value(QStringLiteral("o-dinner")).critical);
    QVERIFY(!byId.value(QStringLiteral("o-show")).critical);
}

void TstOccasionMapper::aPortDayWithNoAllAboardPaintsNothingRed()
{
    // The fail-closed leg. A sea day, or a port day whose all_aboard column the
    // seed never filled, has nothing that says WHICH transit row is the gangway
    // close, so the mapper paints none of them rather than all of them. Red on
    // the wrong row is a traveler who plans their afternoon around 8am.
    QCOMPARE(criticalCount(mapOccasions(seededPortTemplate(QString()))), 0);
    QCOMPARE(criticalCount(mapOccasions(seededPortTemplate(QStringLiteral("   ")))), 0);
    // A day whose all-aboard matches no row on it is quiet too.
    QCOMPARE(criticalCount(mapOccasions(seededPortTemplate(QStringLiteral("17:45")))), 0);
}

void TstOccasionMapper::returnToShipRowIsCriticalOnAPortDay()
{
    const QVector<Occasion> rows = mapOccasions(seededPortTemplate());
    const QHash<QString, Occasion> byId = byIdOf(rows);
    // The red row survives the live swap: it is derived from the row's kind and
    // the day's all-aboard, never written by the mapper or copied off a column.
    QVERIFY(byId.value(QStringLiteral("o-return")).critical);
    // Everything else on the day stays quiet.
    QVERIFY(!byId.value(QStringLiteral("o-ashore")).critical);
    QVERIFY(!byId.value(QStringLiteral("o-excursion")).critical);
    QVERIFY(!byId.value(QStringLiteral("o-lunch")).critical);
    QVERIFY(!byId.value(QStringLiteral("o-dinner")).critical);
    QVERIFY(!byId.value(QStringLiteral("o-show")).critical);
}

void TstOccasionMapper::allAboardEndMakesATransitRowCritical()
{
    // The END, not the start. `port.transit.return` runs 15:00-16:30 against an
    // all_aboard of 16:30, so a rule keyed on start would fire on no seed row.
    OccasionDraft d = draft(QStringLiteral("o-return"), QStringLiteral("15:00"),
                            QStringLiteral("Return to ship"), QStringLiteral("transit"),
                            QStringLiteral("casual"), QStringLiteral("16:30"));
    d.allAboard = kAllAboard;
    QVERIFY(mapOccasions({d}).at(0).critical);

    // A curator who moves all-aboard moves the red row off this one.
    d.allAboard = QStringLiteral("17:00");
    QVERIFY(!mapOccasions({d}).at(0).critical);

    // And the start matching is not the rule: same row, all-aboard on 15:00.
    d.allAboard = QStringLiteral("15:00");
    QVERIFY(!mapOccasions({d}).at(0).critical);
}

void TstOccasionMapper::allAboardMatchesOnUnpaddedTextToo()
{
    // Neither side parses, so the comparison is the raw text. A curator who
    // typed "9:00" on both must still get the red row.
    OccasionDraft d = draft(QStringLiteral("o-return"), QStringLiteral("08:00"),
                            QStringLiteral("Return to ship"), QStringLiteral("transit"),
                            QStringLiteral("casual"), QStringLiteral("9:00"));
    d.allAboard = QStringLiteral(" 9:00 ");
    QVERIFY(mapOccasions({d}).at(0).critical);

    d.allAboard = QStringLiteral("9:30");
    QVERIFY(!mapOccasions({d}).at(0).critical);
}

void TstOccasionMapper::allAboardAloneIsNotEnoughWithoutTheKind()
{
    // The kind leg is still necessary. Brief 05 ends `port.meal.lunch` at 14:30
    // and the dinner row could land on all-aboard by coincidence; neither is
    // the gangway close, so neither goes red.
    OccasionDraft d = draft(QStringLiteral("o-lunch"), QStringLiteral("15:00"),
                            QStringLiteral("Lunch ashore"), QStringLiteral("lunch"),
                            QStringLiteral("casual"), QStringLiteral("16:30"));
    d.allAboard = kAllAboard;
    QVERIFY(!mapOccasions({d}).at(0).critical);
}

void TstOccasionMapper::emptyAllAboardMarksNothingCritical()
{
    // A transit row - the kind that WOULD be red - stays quiet with no
    // all_aboard to identify it. This is the case that now matters.
    OccasionDraft d = draft(QStringLiteral("o-return"), QStringLiteral("15:00"),
                            QStringLiteral("Return to ship"), QStringLiteral("transit"),
                            QStringLiteral("casual"), QStringLiteral("16:30"));
    d.allAboard = QString();
    QVERIFY(!mapOccasions({d}).at(0).critical);
    d.allAboard = QStringLiteral("   ");
    QVERIFY(!mapOccasions({d}).at(0).critical);
    // A transit row with no end of its own is unidentifiable too.
    d.end = QString();
    d.allAboard = kAllAboard;
    QVERIFY(!mapOccasions({d}).at(0).critical);
}

void TstOccasionMapper::seaDayHasNoCriticalRow()
{
    for (const Occasion &row : mapOccasions(seaTemplate()))
        QVERIFY2(!row.critical, qPrintable(row.name));
}

void TstOccasionMapper::sortsByStartThenEmptyThenLabelThenId()
{
    QVector<OccasionDraft> rows;
    rows.append(draft(QStringLiteral("z1"), QStringLiteral("15:00"),
                      QStringLiteral("Return to ship"), QStringLiteral("transit"),
                      QStringLiteral("casual")));
    rows.append(draft(QStringLiteral("z2"), QString(), QStringLiteral("Zeta"),
                      QStringLiteral("other"), QString()));
    rows.append(draft(QStringLiteral("z3"), QStringLiteral("09:00"),
                      QStringLiteral("Port time / excursion"), QStringLiteral("excursion"),
                      QStringLiteral("active / sportswear")));
    QCOMPARE(namesOf(mapOccasions(rows)),
             (QStringList{QStringLiteral("Port time / excursion"),
                          QStringLiteral("Return to ship"), QStringLiteral("Zeta")}));

    // Two empty starts order by label, then by id.
    QVector<OccasionDraft> ties;
    ties.append(draft(QStringLiteral("b"), QString(), QStringLiteral("Zeta"),
                      QStringLiteral("other"), QString()));
    ties.append(draft(QStringLiteral("a"), QString(), QStringLiteral("Zeta"),
                      QStringLiteral("other"), QString()));
    ties.append(draft(QStringLiteral("c"), QString(), QStringLiteral("Alpha"),
                      QStringLiteral("other"), QString()));
    const QVector<Occasion> tied = mapOccasions(ties);
    QCOMPARE(tied.at(0).id, QStringLiteral("c"));
    QCOMPARE(tied.at(1).id, QStringLiteral("a"));
    QCOMPARE(tied.at(2).id, QStringLiteral("b"));

    // Two rows on the same minute order by label, then by id.
    QVector<OccasionDraft> sameMinute;
    sameMinute.append(draft(QStringLiteral("m2"), QStringLiteral("09:00"),
                            QStringLiteral("Beta"), QStringLiteral("other"), QString()));
    sameMinute.append(draft(QStringLiteral("m1"), QStringLiteral("09:00"),
                            QStringLiteral("Beta"), QStringLiteral("other"), QString()));
    sameMinute.append(draft(QStringLiteral("m3"), QStringLiteral("09:00"),
                            QStringLiteral("Alpha"), QStringLiteral("other"), QString()));
    const QVector<Occasion> minute = mapOccasions(sameMinute);
    QCOMPARE(minute.at(0).id, QStringLiteral("m3"));
    QCOMPARE(minute.at(1).id, QStringLiteral("m1"));
    QCOMPARE(minute.at(2).id, QStringLiteral("m2"));
}

void TstOccasionMapper::overlappingRowsAreBothKeptInStartOrder()
{
    QVector<OccasionDraft> rows;
    rows.append(draft(QStringLiteral("o-lunch"), QStringLiteral("13:00"),
                      QStringLiteral("Lunch ashore"), QStringLiteral("lunch"),
                      QStringLiteral("casual")));
    rows.append(draft(QStringLiteral("o-excursion"), QStringLiteral("09:00"),
                      QStringLiteral("Port time / excursion"), QStringLiteral("excursion"),
                      QStringLiteral("active / sportswear")));
    rows[0].end = QStringLiteral("14:30");
    rows[1].end = QStringLiteral("14:00"); // the two windows overlap
    const QVector<Occasion> mapped = mapOccasions(rows);
    QCOMPARE(mapped.size(), 2);
    QCOMPARE(mapped.at(0).name, QStringLiteral("Port time / excursion"));
    QCOMPARE(mapped.at(0).end, QStringLiteral("14:00")); // carried, never painted
    QCOMPARE(mapped.at(1).name, QStringLiteral("Lunch ashore"));
    QCOMPARE(mapped.at(1).end, QStringLiteral("14:30"));
}

void TstOccasionMapper::emptyDraftsMapToAnEmptyList()
{
    QVERIFY(mapOccasions({}).isEmpty());
    QVERIFY(mapOccasionItems(QJsonArray(), kDay, kAllAboard).isEmpty());
}

void TstOccasionMapper::itemsMapThroughTheSameRules()
{
    QJsonArray items;
    QJsonObject ret = item(QStringLiteral("o-return"), QStringLiteral("day-old"),
                           QStringLiteral("15:00"), QStringLiteral("Return to ship"),
                           QStringLiteral("transit"), QStringLiteral("casual"));
    ret.insert(QStringLiteral("end"), QStringLiteral("16:30"));
    ret.insert(QStringLiteral("eyebrow"), QStringLiteral("BACK ABOARD"));
    ret.insert(QStringLiteral("detail"), QStringLiteral("The gangway closes early today."));
    items.append(ret);
    items.append(item(QStringLiteral("o-excursion"), QStringLiteral("day-old"),
                      QStringLiteral("09:00"), QStringLiteral("Port time / excursion"),
                      QStringLiteral("excursion"), QStringLiteral("active / sportswear")));

    const QVector<Occasion> mapped = mapOccasionItems(items, kDay, kAllAboard);
    QCOMPARE(mapped.size(), 2);
    QCOMPARE(mapped.at(0).name, QStringLiteral("Port time / excursion"));

    const Occasion &row = mapped.at(1);
    QCOMPARE(row.id, QStringLiteral("o-return"));
    QCOMPARE(row.dayId, kDay);
    QCOMPARE(row.time, QStringLiteral("3:00 PM"));
    QCOMPARE(row.start, QStringLiteral("15:00"));
    QCOMPARE(row.end, QStringLiteral("16:30"));
    QCOMPARE(row.kind, QStringLiteral("transit"));
    QCOMPARE(row.note, QStringLiteral("casual"));
    QCOMPARE(row.eyebrow, QStringLiteral("BACK ABOARD"));
    QCOMPARE(row.detail, QStringLiteral("The gangway closes early today."));
    QVERIFY(row.critical);
}

void TstOccasionMapper::itemsCarryTheDaysAllAboardIntoTheRule()
{
    // The seam the defect lived in: `all_aboard` is a `days` column, so it
    // cannot arrive on an item. It is the caller's third argument or it is
    // nowhere, and when it is nowhere no row is red.
    QJsonArray items;
    QJsonObject ret = item(QStringLiteral("o-return"), kDay, QStringLiteral("15:00"),
                           QStringLiteral("Return to ship"), QStringLiteral("transit"),
                           QStringLiteral("casual"));
    ret.insert(QStringLiteral("end"), QStringLiteral("16:30"));
    items.append(ret);
    QJsonObject ashore = item(QStringLiteral("o-ashore"), kDay, QStringLiteral("08:00"),
                              QStringLiteral("Ashore / tender"), QStringLiteral("transit"),
                              QStringLiteral("casual"));
    ashore.insert(QStringLiteral("end"), QStringLiteral("09:00"));
    items.append(ashore);

    const QVector<Occasion> withAboard = mapOccasionItems(items, kDay, kAllAboard);
    QCOMPARE(criticalCount(withAboard), 1);
    QVERIFY(byIdOf(withAboard).value(QStringLiteral("o-return")).critical);
    QVERIFY(!byIdOf(withAboard).value(QStringLiteral("o-ashore")).critical);

    // No all-aboard: two `transit` rows, and neither goes red.
    QCOMPARE(criticalCount(mapOccasionItems(items, kDay, QString())), 0);
}

void TstOccasionMapper::nonObjectItemsAreSkipped()
{
    QJsonArray items;
    items.append(QJsonValue(QStringLiteral("o-return")));
    items.append(QJsonValue(7));
    items.append(QJsonValue::Null);
    items.append(item(QStringLiteral("o-lunch"), QStringLiteral("day-old"),
                      QStringLiteral("13:00"), QStringLiteral("Lunch ashore"),
                      QStringLiteral("lunch"), QStringLiteral("casual")));
    const QVector<Occasion> mapped = mapOccasionItems(items, kDay, kAllAboard);
    QCOMPARE(mapped.size(), 1);
    QCOMPARE(mapped.at(0).id, QStringLiteral("o-lunch"));
}

void TstOccasionMapper::missingItemKeysMapToEmptyStrings()
{
    QJsonArray items;
    QJsonObject bare;
    bare.insert(QStringLiteral("id"), QStringLiteral("o-bare"));
    items.append(bare);
    const QVector<Occasion> mapped = mapOccasionItems(items, kDay, kAllAboard);
    QCOMPARE(mapped.size(), 1);
    const Occasion &row = mapped.at(0);
    QCOMPARE(row.id, QStringLiteral("o-bare"));
    QCOMPARE(row.dayId, kDay);
    QVERIFY(row.name.isEmpty()); // no label and no kind is an empty title, not copy
    QVERIFY(row.time.isEmpty());
    QVERIFY(row.start.isEmpty());
    QVERIFY(row.end.isEmpty());
    QVERIFY(row.note.isEmpty());
    QVERIFY(row.eyebrow.isEmpty());
    QVERIFY(row.detail.isEmpty());
    QVERIFY(!row.critical);
}

QTEST_MAIN(TstOccasionMapper)
#include "tst_occasion_mapper.moc"
