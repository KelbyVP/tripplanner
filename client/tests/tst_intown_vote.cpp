#include <QObject>
#include <QTest>
#include <QTemporaryDir>
#include "InTownVoteService.h"
#include "TasteProfile.h"
#include "TasteProfileService.h"

class tst_intown_vote : public QObject
{
    Q_OBJECT

private slots:
    void testRankCyclingK24();
    void testUniqueRanksK24();
    void testFourthUpIsRefusedK24();
    void testHardTagProjectionK41();
    void testJsonRoundtrip();
    void testHardProjectionReadsTheProfileOnce();
};

class CountingTasteService : public TasteProfileService
{
public:
    using TasteProfileService::TasteProfileService;

    mutable int loads{0};

    TasteProfile loadProfile(const QString &travelerId) const override
    {
        ++loads;
        return TasteProfileService::loadProfile(travelerId);
    }
};

void tst_intown_vote::testRankCyclingK24()
{
    InTownVoteService votes;
    const QString opt = QStringLiteral("card_1");

    // Unmarked initially
    QCOMPARE(votes.getRankForOption(opt), 0);
    QCOMPARE(votes.getMarkTypeForOption(opt), QStringLiteral("unmarked"));

    // 1st cycle -> Rank 1
    votes.cycleRank(opt);
    QCOMPARE(votes.getRankForOption(opt), 1);
    QCOMPARE(votes.getMarkTypeForOption(opt), QStringLiteral("up"));

    // 2nd cycle -> Rank 2
    votes.cycleRank(opt);
    QCOMPARE(votes.getRankForOption(opt), 2);
    QCOMPARE(votes.getMarkTypeForOption(opt), QStringLiteral("up"));

    // 3rd cycle -> Rank 3
    votes.cycleRank(opt);
    QCOMPARE(votes.getRankForOption(opt), 3);
    QCOMPARE(votes.getMarkTypeForOption(opt), QStringLiteral("up"));

    // 4th cycle -> Unmarked
    votes.cycleRank(opt);
    QCOMPARE(votes.getRankForOption(opt), 0);
    QCOMPARE(votes.getMarkTypeForOption(opt), QStringLiteral("unmarked"));
}

void tst_intown_vote::testUniqueRanksK24()
{
    InTownVoteService votes;
    const QString optA = QStringLiteral("card_a");
    const QString optB = QStringLiteral("card_b");

    // Give optA Rank 1
    votes.cycleRank(optA);
    QCOMPARE(votes.getRankForOption(optA), 1);

    // Give optB Rank 1 (optA must be demoted per K24)
    votes.cycleRank(optB);
    QCOMPARE(votes.getRankForOption(optB), 1);
    QCOMPARE(votes.getRankForOption(optA), 0); // Demoted!
}

void tst_intown_vote::testFourthUpIsRefusedK24()
{
    InTownVoteService votes;
    const QStringList four = {QStringLiteral("a"), QStringLiteral("b"),
                              QStringLiteral("c"), QStringLiteral("d")};
    votes.setMark(four[0], QStringLiteral("up"), 1);
    votes.setMark(four[1], QStringLiteral("up"), 2);
    votes.setMark(four[2], QStringLiteral("up"), 3);

    // K24: a fourth up is refused - the three standing ranks do not move.
    votes.cycleRank(four[3]);
    QCOMPARE(votes.getMarkTypeForOption(four[3]), QStringLiteral("unmarked"));
    QCOMPARE(votes.getRankForOption(four[0]), 1);
    QCOMPARE(votes.getRankForOption(four[1]), 2);
    QCOMPARE(votes.getRankForOption(four[2]), 3);
}

void tst_intown_vote::testHardTagProjectionK41()
{
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    TasteProfileService tasteService(tempDir.path());

    // Traveler with shellfish allergy
    TasteProfile profile;
    profile.travelerId = QStringLiteral("traveler_jill");
    profile.hardFood = QStringList{QStringLiteral("shellfish")};
    profile.hardActivity = QStringList{QStringLiteral("boat")};
    tasteService.saveProfile(profile);

    InTownVoteService votes;

    QHash<QString, QStringList> candidateCards;
    candidateCards[QStringLiteral("card_fort")] = QStringList{QStringLiteral("history"), QStringLiteral("walk")};
    candidateCards[QStringLiteral("card_oysters")] = QStringList{QStringLiteral("lunch"), QStringLiteral("shellfish")};
    candidateCards[QStringLiteral("card_harbour_cruise")] = QStringList{QStringLiteral("tour"), QStringLiteral("boat")};

    // Run K41 projection
    votes.projectHardConstraints(QStringLiteral("traveler_jill"), candidateCards, tasteService);

    // Oyster and boat cards must be auto-marked "cant"
    QCOMPARE(votes.getMarkTypeForOption(QStringLiteral("card_oysters")), QStringLiteral("cant"));
    QCOMPARE(votes.getMarkTypeForOption(QStringLiteral("card_harbour_cruise")), QStringLiteral("cant"));

    // Fort card remains unmarked
    QCOMPARE(votes.getMarkTypeForOption(QStringLiteral("card_fort")), QStringLiteral("unmarked"));
}

void tst_intown_vote::testJsonRoundtrip()
{
    InTownVoteService votes;
    votes.setMark(QStringLiteral("opt_1"), QStringLiteral("up"), 1);
    votes.setMark(QStringLiteral("opt_2"), QStringLiteral("cant"), 0);
    votes.setMark(QStringLiteral("opt_3"), QStringLiteral("skip"), 0);

    QJsonObject json = votes.toJson();

    InTownVoteService loaded;
    loaded.fromJson(json);

    QCOMPARE(loaded.getMarkTypeForOption(QStringLiteral("opt_1")), QStringLiteral("up"));
    QCOMPARE(loaded.getRankForOption(QStringLiteral("opt_1")), 1);
    QCOMPARE(loaded.getMarkTypeForOption(QStringLiteral("opt_2")), QStringLiteral("cant"));
    QCOMPARE(loaded.getMarkTypeForOption(QStringLiteral("opt_3")), QStringLiteral("skip"));

    QJsonObject loose;
    loose.insert(QStringLiteral("opt_s"), QStringLiteral("skip"));
    loose.insert(QStringLiteral("opt_n"), 2);
    loaded.fromJson(loose);
    QCOMPARE(loaded.getMarkTypeForOption(QStringLiteral("opt_s")), QStringLiteral("skip"));
    QCOMPARE(loaded.getRankForOption(QStringLiteral("opt_s")), 0);
    QCOMPARE(loaded.getMarkTypeForOption(QStringLiteral("opt_n")), QStringLiteral("up"));
    QCOMPARE(loaded.getRankForOption(QStringLiteral("opt_n")), 2);
}

void tst_intown_vote::testHardProjectionReadsTheProfileOnce()
{
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    CountingTasteService tasteService(tempDir.path());

    TasteProfile profile;
    profile.travelerId = QStringLiteral("traveler_jill");
    profile.hardFood = QStringList{QStringLiteral("shellfish")};
    profile.hardActivity = QStringList{QStringLiteral("boat")};
    QVERIFY(tasteService.saveProfile(profile));
    tasteService.loads = 0;

    InTownVoteService votes;
    QHash<QString, QStringList> candidateCards;
    candidateCards.insert(QStringLiteral("card_fort"),
                          QStringList{QStringLiteral("history"), QStringLiteral("walk")});
    candidateCards.insert(QStringLiteral("card_oysters"),
                          QStringList{QStringLiteral("lunch"), QStringLiteral("shellfish")});
    candidateCards.insert(QStringLiteral("card_harbour_cruise"),
                          QStringList{QStringLiteral("tour"), QStringLiteral("boat")});

    votes.projectHardConstraints(QStringLiteral("traveler_jill"), candidateCards, tasteService);

    QCOMPARE(tasteService.loads, 1);
    QCOMPARE(votes.getMarkTypeForOption(QStringLiteral("card_oysters")), QStringLiteral("cant"));
    QCOMPARE(votes.getMarkTypeForOption(QStringLiteral("card_harbour_cruise")),
             QStringLiteral("cant"));
    QCOMPARE(votes.getMarkTypeForOption(QStringLiteral("card_fort")), QStringLiteral("unmarked"));
}

QTEST_MAIN(tst_intown_vote)
#include "tst_intown_vote.moc"
