// Brief 14 seam 3: the pure leave-by group composer.
//
// Raw `checkins` rows in, composed lines out. There is no clock read here, no
// file, no transport and no Network module: `now` arrives as an argument
// exactly as it does in LeaveByEngine, which is what lets a 50-minute-old row
// and a five-hour-old row be two ordinary test cases rather than two waits.
//
// What this file has to prove:
//   K9   the dot is ladderOf(int) over the STORED slack. No second threshold.
//   K10  one row per created_by, the newest `created` winning.
//   K12  >45 min is stale, >4 h / another day / an empty `created` is omitted.
//   K13  the reader is "You", and no line ever says "near you".
//   K14  every painted line comes from a constant template, each <= 6 words,
//        and no template carries an email, an id or a coordinate.
//   K18  slack ascending, missing slack last, then display_name.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDate>
#include <QDateTime>
#include <QJsonObject>
#include <QString>
#include <QTime>
#include <QTimeZone>
#include <QVector>

#include "GroupLine.h"

namespace {

/// The instant every case is composed at. Fixed, so "50 minutes ago" is a
/// subtraction rather than a wait.
QDateTime now()
{
    return QDateTime(QDate(2026, 9, 28), QTime(14, 30), QTimeZone::UTC);
}

/// The checkins wire writes `created` as "YYYY-MM-DD HH:MM:SS.sssZ" - a space, not a
/// T. The raw rows below are spelled the way the wire spells them so the parser
/// is tested against the real shape, not against a convenient one.
QString stamp(const QDateTime &when)
{
    return when.toUTC().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz")) + QStringLiteral("Z");
}

/// One raw list item, as the collection returns it with expand=created_by.
QJsonObject raw(const QString &author, const QString &displayName,
                const QString &status, const QDateTime &created,
                const QString &id = QStringLiteral("c1"))
{
    QJsonObject user;
    user.insert(QStringLiteral("display_name"), displayName);
    QJsonObject expand;
    expand.insert(QStringLiteral("created_by"), user);

    QJsonObject row;
    row.insert(QStringLiteral("id"), id);
    row.insert(QStringLiteral("created_by"), author);
    row.insert(QStringLiteral("status"), status);
    row.insert(QStringLiteral("created"), stamp(created));
    row.insert(QStringLiteral("expand"), expand);
    return row;
}

QJsonObject withSlack(QJsonObject row, int minutes)
{
    row.insert(QStringLiteral("slack_minutes"), minutes);
    return row;
}

int wordCount(const QString &text)
{
    return text.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts).size();
}

} // namespace

class TstGroupLine : public QObject
{
    Q_OBJECT

private slots:
    void selfPaintsYouAndNeverNearYou();
    void twentyFiveMinutesOfSlackWarns();
    void eightyMinutesOfSlackIsOk();
    void negativeSlackAlerts();
    void aMissingSlackIsOk();
    void fiftyMinutesOldPaintsLastSeenAndWarns();
    void fiveHoursOldIsOmitted();
    void stoppedIsOmitted();
    void anEmptyDisplayNameIsOmitted();
    void anotherDayIsOmitted();
    void anEmptyCreatedIsOmitted();
    void anUnknownStatusIsOmitted();
    void aStaleAlertStaysAnAlert();
    void newestPerAuthorWins();
    void twoTapsInTheSameMillisecondResolveOnId();
    void sortsSlackAscendingThenName();
    void everyTemplateIsSixWordsOrFewerAndSaysNothingBanned();
    void aLineKeyInTheRawRowIsIgnored();
};

void TstGroupLine::selfPaintsYouAndNeverNearYou()
{
    // K13. The reader is "You". Their own display_name is never painted, and
    // the line the brief bans by name is not the one that comes out.
    const QVector<QJsonObject> rows{
        withSlack(raw(QStringLiteral("u-self"), QStringLiteral("Kelby"),
                      QStringLiteral("heading_back"), now().addSecs(-60)),
                  40)};

    const QVector<GroupLineRow> out =
        GroupLine::compose(rows, QStringLiteral("u-self"), now());

    QCOMPARE(out.size(), 1);
    QCOMPARE(out.at(0).line, QStringLiteral("You - heading back"));
    QVERIFY(!out.at(0).line.contains(QStringLiteral("near you")));
    QVERIFY(!out.at(0).line.contains(QStringLiteral("Kelby")));
    QCOMPARE(out.at(0).dot, QStringLiteral("ok"));
}

void TstGroupLine::twentyFiveMinutesOfSlackWarns()
{
    // K9. 25 is under kCalmFromMin and not negative, so ladderOf says warn -
    // and the composer asks ladderOf rather than holding a 30 of its own.
    const QVector<QJsonObject> rows{
        withSlack(raw(QStringLiteral("u-jill"), QStringLiteral("Jill"),
                      QStringLiteral("still_out"), now().addSecs(-120)),
                  25)};

    const QVector<GroupLineRow> out =
        GroupLine::compose(rows, QStringLiteral("u-self"), now());

    QCOMPARE(out.size(), 1);
    QCOMPARE(out.at(0).line, QStringLiteral("Jill - still ashore"));
    QCOMPARE(out.at(0).dot, QStringLiteral("warn"));
}

void TstGroupLine::eightyMinutesOfSlackIsOk()
{
    const QVector<QJsonObject> rows{
        withSlack(raw(QStringLiteral("u-jill"), QStringLiteral("Jill"),
                      QStringLiteral("at_pier"), now().addSecs(-120)),
                  80)};

    const QVector<GroupLineRow> out =
        GroupLine::compose(rows, QStringLiteral("u-self"), now());

    QCOMPARE(out.size(), 1);
    QCOMPARE(out.at(0).line, QStringLiteral("Jill - at the pier"));
    QCOMPARE(out.at(0).dot, QStringLiteral("ok"));
}

void TstGroupLine::negativeSlackAlerts()
{
    const QVector<QJsonObject> rows{
        withSlack(raw(QStringLiteral("u-jill"), QStringLiteral("Jill"),
                      QStringLiteral("still_out"), now().addSecs(-120)),
                  -1)};

    const QVector<GroupLineRow> out =
        GroupLine::compose(rows, QStringLiteral("u-self"), now());

    QCOMPARE(out.size(), 1);
    QCOMPARE(out.at(0).dot, QStringLiteral("alert"));
}

void TstGroupLine::aMissingSlackIsOk()
{
    // K8. A traveler with no leave-by answer yet still gets to say where they
    // are, and an absent number is not a bad number: the dot stays calm.
    const QVector<QJsonObject> rows{raw(QStringLiteral("u-jill"),
                                        QStringLiteral("Jill"),
                                        QStringLiteral("still_out"),
                                        now().addSecs(-120))};

    const QVector<GroupLineRow> out =
        GroupLine::compose(rows, QStringLiteral("u-self"), now());

    QCOMPARE(out.size(), 1);
    QCOMPARE(out.at(0).dot, QStringLiteral("ok"));
    QVERIFY(!out.at(0).hasSlack);
}

void TstGroupLine::fiftyMinutesOldPaintsLastSeenAndWarns()
{
    // K12. Past 45 minutes the verb stops being a claim about now, so the line
    // says when it was said instead of what it said, and the dot cannot stay ok.
    const QVector<QJsonObject> rows{
        withSlack(raw(QStringLiteral("u-jill"), QStringLiteral("Jill"),
                      QStringLiteral("heading_back"), now().addSecs(-50 * 60)),
                  80)};

    const QVector<GroupLineRow> out =
        GroupLine::compose(rows, QStringLiteral("u-self"), now());

    QCOMPARE(out.size(), 1);
    QCOMPARE(out.at(0).line, QStringLiteral("Jill - last seen 50 min ago"));
    QCOMPARE(out.at(0).dot, QStringLiteral("warn"));
}

void TstGroupLine::fiveHoursOldIsOmitted()
{
    const QVector<QJsonObject> rows{raw(QStringLiteral("u-jill"),
                                        QStringLiteral("Jill"),
                                        QStringLiteral("heading_back"),
                                        now().addSecs(-5 * 3600))};

    QVERIFY(GroupLine::compose(rows, QStringLiteral("u-self"), now()).isEmpty());
}

void TstGroupLine::stoppedIsOmitted()
{
    // K7. `stopped` is the withdrawal of consent, so it paints nothing at all -
    // not a greyed row, which would still be a report about a person.
    const QVector<QJsonObject> rows{raw(QStringLiteral("u-jill"),
                                        QStringLiteral("Jill"),
                                        QStringLiteral("stopped"),
                                        now().addSecs(-60))};

    QVERIFY(GroupLine::compose(rows, QStringLiteral("u-self"), now()).isEmpty());
}

void TstGroupLine::anEmptyDisplayNameIsOmitted()
{
    // A row whose author cannot be named would paint a dot beside nothing, or
    // beside an id. Neither is a line a traveler can read, so it is dropped.
    const QVector<QJsonObject> rows{raw(QStringLiteral("u-jill"), QString(),
                                        QStringLiteral("still_out"),
                                        now().addSecs(-60))};

    QVERIFY(GroupLine::compose(rows, QStringLiteral("u-self"), now()).isEmpty());
}

void TstGroupLine::anotherDayIsOmitted()
{
    // Two hours old but yesterday: inside the four-hour drop and still not a
    // fact about today's port call.
    const QVector<QJsonObject> rows{raw(QStringLiteral("u-jill"),
                                        QStringLiteral("Jill"),
                                        QStringLiteral("still_out"),
                                        QDateTime(QDate(2026, 9, 27), QTime(23, 30),
                                                  QTimeZone::UTC))};

    QVERIFY(GroupLine::compose(rows,
                               QStringLiteral("u-self"),
                               QDateTime(QDate(2026, 9, 28), QTime(1, 30),
                                         QTimeZone::UTC))
                .isEmpty());
}

void TstGroupLine::anEmptyCreatedIsOmitted()
{
    // The autodate defect, painted. A row with no `created` has no age, and a
    // row with no age must not be shown as though it were current.
    QJsonObject row = raw(QStringLiteral("u-jill"), QStringLiteral("Jill"),
                          QStringLiteral("still_out"), now().addSecs(-60));
    row.insert(QStringLiteral("created"), QString());

    QVERIFY(GroupLine::compose({row}, QStringLiteral("u-self"), now()).isEmpty());
}

void TstGroupLine::anUnknownStatusIsOmitted()
{
    // A verb this build does not recognise has no template, and inventing a
    // line for it would be painting a guess about a person.
    const QVector<QJsonObject> rows{raw(QStringLiteral("u-jill"),
                                        QStringLiteral("Jill"),
                                        QStringLiteral("boarding"),
                                        now().addSecs(-60))};

    QVERIFY(GroupLine::compose(rows, QStringLiteral("u-self"), now()).isEmpty());
}

void TstGroupLine::aStaleAlertStaysAnAlert()
{
    // Staleness raises a calm dot; it must not lower a standing one. A traveler
    // who was already past their leave-by an hour ago is not less late now.
    const QVector<QJsonObject> rows{
        withSlack(raw(QStringLiteral("u-jill"), QStringLiteral("Jill"),
                      QStringLiteral("still_out"), now().addSecs(-70 * 60)),
                  -5)};

    const QVector<GroupLineRow> out =
        GroupLine::compose(rows, QStringLiteral("u-self"), now());

    QCOMPARE(out.size(), 1);
    QCOMPARE(out.at(0).line, QStringLiteral("Jill - last seen 70 min ago"));
    QCOMPARE(out.at(0).dot, QStringLiteral("alert"));
}

void TstGroupLine::twoTapsInTheSameMillisecondResolveOnId()
{
    // C46's class, on the client. Append-only plus a millisecond stamp means a
    // tie is a routine outcome, and a tie with no tiebreak paints whichever row
    // the hash happened to hand over first.
    const QDateTime same = now().addSecs(-60);
    const QVector<QJsonObject> rows{
        withSlack(raw(QStringLiteral("u-jill"), QStringLiteral("Jill"),
                      QStringLiteral("still_out"), same, QStringLiteral("c1")),
                  10),
        withSlack(raw(QStringLiteral("u-jill"), QStringLiteral("Jill"),
                      QStringLiteral("at_pier"), same, QStringLiteral("c2")),
                  90)};

    const QVector<GroupLineRow> forward =
        GroupLine::compose(rows, QStringLiteral("u-self"), now());
    const QVector<GroupLineRow> reversed = GroupLine::compose(
        QVector<QJsonObject>{rows.at(1), rows.at(0)}, QStringLiteral("u-self"), now());

    QCOMPARE(forward.size(), 1);
    QCOMPARE(forward.at(0).line, QStringLiteral("Jill - at the pier"));
    QCOMPARE(reversed.at(0).line, forward.at(0).line);
}

void TstGroupLine::newestPerAuthorWins()
{
    // K10. Append-only means an author has a history; the card has one line.
    const QVector<QJsonObject> rows{
        withSlack(raw(QStringLiteral("u-jill"), QStringLiteral("Jill"),
                      QStringLiteral("still_out"), now().addSecs(-600),
                      QStringLiteral("c1")),
                  10),
        withSlack(raw(QStringLiteral("u-jill"), QStringLiteral("Jill"),
                      QStringLiteral("at_pier"), now().addSecs(-60),
                      QStringLiteral("c2")),
                  90)};

    const QVector<GroupLineRow> out =
        GroupLine::compose(rows, QStringLiteral("u-self"), now());

    QCOMPARE(out.size(), 1);
    QCOMPARE(out.at(0).line, QStringLiteral("Jill - at the pier"));
    QCOMPARE(out.at(0).dot, QStringLiteral("ok"));
}

void TstGroupLine::sortsSlackAscendingThenName()
{
    // K18. Tightest first, because that is the row someone has to act on; an
    // author with no number at all sorts last rather than sorting as zero.
    const QVector<QJsonObject> rows{
        withSlack(raw(QStringLiteral("u-b"), QStringLiteral("Bea"),
                      QStringLiteral("still_out"), now().addSecs(-60),
                      QStringLiteral("cb")),
                  40),
        raw(QStringLiteral("u-c"), QStringLiteral("Clint"),
            QStringLiteral("still_out"), now().addSecs(-60), QStringLiteral("cc")),
        withSlack(raw(QStringLiteral("u-a"), QStringLiteral("Alex"),
                      QStringLiteral("still_out"), now().addSecs(-60),
                      QStringLiteral("ca")),
                  10),
        withSlack(raw(QStringLiteral("u-d"), QStringLiteral("Dana"),
                      QStringLiteral("still_out"), now().addSecs(-60),
                      QStringLiteral("cd")),
                  40)};

    const QVector<GroupLineRow> out =
        GroupLine::compose(rows, QStringLiteral("u-self"), now());

    QCOMPARE(out.size(), 4);
    QCOMPARE(out.at(0).line, QStringLiteral("Alex - still ashore"));
    QCOMPARE(out.at(1).line, QStringLiteral("Bea - still ashore"));
    QCOMPARE(out.at(2).line, QStringLiteral("Dana - still ashore"));
    QCOMPARE(out.at(3).line, QStringLiteral("Clint - still ashore"));
}

void TstGroupLine::everyTemplateIsSixWordsOrFewerAndSaysNothingBanned()
{
    // K14. The lines are constants in one place, so this case can read all of
    // them. The banned stems are the ones the brief names: a position claim, a
    // countdown, and anything that would leak an address or a coordinate.
    const QStringList all = GroupLine::templates();
    QVERIFY(all.size() >= 4);
    for (const QString &line : all) {
        QVERIFY2(wordCount(line) <= 6, qPrintable(line));
        QVERIFY2(!line.contains(QStringLiteral("near you")), qPrintable(line));
        QVERIFY2(!line.contains(QStringLiteral("min out")), qPrintable(line));
        QVERIFY2(!line.contains(QLatin1Char('@')), qPrintable(line));
        QVERIFY2(!line.contains(QStringLiteral("lat")), qPrintable(line));
        QVERIFY2(!line.contains(QStringLiteral("lon")), qPrintable(line));
        QVERIFY2(!line.contains(QStringLiteral("GPS")), qPrintable(line));
    }
}

void TstGroupLine::aLineKeyInTheRawRowIsIgnored()
{
    // K23. The cache holds raw rows and nothing else. A `line` key that arrived
    // from somewhere must never be painted: the composer is the only author of
    // a painted string, and a stored line would be an unreviewed one.
    QJsonObject row = withSlack(raw(QStringLiteral("u-jill"), QStringLiteral("Jill"),
                                    QStringLiteral("still_out"), now().addSecs(-60)),
                                40);
    row.insert(QStringLiteral("line"), QStringLiteral("Jill - near you"));
    row.insert(QStringLiteral("dot"), QStringLiteral("alert"));

    const QVector<GroupLineRow> out =
        GroupLine::compose({row}, QStringLiteral("u-self"), now());

    QCOMPARE(out.size(), 1);
    QCOMPARE(out.at(0).line, QStringLiteral("Jill - still ashore"));
    QCOMPARE(out.at(0).dot, QStringLiteral("ok"));
}

QTEST_MAIN(TstGroupLine)
#include "tst_group_line.moc"
