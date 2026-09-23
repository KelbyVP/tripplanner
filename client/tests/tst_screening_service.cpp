// Brief 19 PR 1. The screening seam: fail-closed defaults (K3), the null
// backend, a fake backend, the severity order and worst-wins across all seven
// categories of K5, and the ready() gate that alone can produce Proposed (K7).
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QByteArray>
#include <QSet>
#include <QString>
#include <QVector>

#include "screening/NullScreenBackend.h"
#include "screening/ScreeningService.h"

#include "fake/FakeScreenBackend.h"

namespace {

QVector<ScreenCategory> allCategories()
{
    QVector<ScreenCategory> all;
    for (int i = 0; i < kScreenCategoryCount; ++i)
        all.append(static_cast<ScreenCategory>(i));
    return all;
}

ScreenReading classified(const QVector<ScreenCategory> &fired)
{
    ScreenReading reading;
    reading.state = ScreenReadingState::Classified;
    for (ScreenCategory category : fired)
        reading.findings.append(ScreenFinding{category, 0.9f});
    return reading;
}

} // namespace

class TstScreeningService : public QObject
{
    Q_OBJECT

private slots:
    void defaultsFailClosed();
    void severityIsAStrictTotalOrder();
    void tokensRoundTripAndRefuseAnUnknownOne();
    void nullBackendIsNeverReadyAndClassifiesNothing();
    void nullBackendHoldsEveryItemBack();
    void readyBackendWithNoFindingProposes();
    void unreadyBackendNeverProposes();
    void unreadyBackendStillNamesItsReason();
    void everySingleCategoryHoldsBack();
    void worstWinsOnEveryPairInBothOrders();
    void everyFiredCategoryIsCarriedAndDeduped();
    void cannotClassifyWithFindingsStillHoldsBack();
    void serviceReadyMirrorsTheBackendAndPassesBytesThrough();
    void aModelKeyIsCompleteOnlyWithAllThreePartsAndNeverMatchesAnUnknown();
    void anUnreadyServiceNamesNoModelHoweverLoudlyTheBackendNamesOne();
};

// K3. Nothing here is set by a caller. A struct that forgets to say anything
// must read as "not classified" and "held back", never as clean.
void TstScreeningService::defaultsFailClosed()
{
    const ScreenReading reading;
    QVERIFY(reading.state == ScreenReadingState::CannotClassify);
    QVERIFY(reading.findings.isEmpty());

    const ScreenVerdict verdict;
    QVERIFY(verdict.outcome == ScreenOutcome::HeldBack);
    QVERIFY(!verdict.classified);
    QVERIFY(!verdict.reason.has_value());
    QVERIFY(verdict.categories.isEmpty());

    const ScreenFinding finding;
    QVERIFY(finding.category == ScreenCategory::Nudity);
    QCOMPARE(finding.confidence, 0.0f);

    // Zero is the safe value in both enums, so a zeroed struct is safe too.
    QCOMPARE(static_cast<int>(ScreenOutcome::HeldBack), 0);
    QCOMPARE(static_cast<int>(ScreenReadingState::CannotClassify), 0);
}

void TstScreeningService::severityIsAStrictTotalOrder()
{
    const QVector<ScreenCategory> all = allCategories();
    QCOMPARE(all.size(), 7);

    QSet<int> seen;
    for (ScreenCategory category : all) {
        const int severity = screenSeverity(category);
        QVERIFY(severity >= 0);
        QVERIFY2(!seen.contains(severity), qPrintable(screenCategoryToken(category)));
        seen.insert(severity);
    }

    // Worst first, by the cost of the mistake. A nude or an intimate scene
    // cannot be unseen; a credential can be used; a medical detail is private;
    // another family's child is not ours to publish; the last two are taste.
    QVERIFY(screenSeverity(ScreenCategory::Nudity)
            > screenSeverity(ScreenCategory::IntimateContext));
    QVERIFY(screenSeverity(ScreenCategory::IntimateContext)
            > screenSeverity(ScreenCategory::Document));
    QVERIFY(screenSeverity(ScreenCategory::Document)
            > screenSeverity(ScreenCategory::Medical));
    QVERIFY(screenSeverity(ScreenCategory::Medical)
            > screenSeverity(ScreenCategory::OtherChildren));
    QVERIFY(screenSeverity(ScreenCategory::OtherChildren)
            > screenSeverity(ScreenCategory::Screenshot));
    QVERIFY(screenSeverity(ScreenCategory::Screenshot)
            > screenSeverity(ScreenCategory::Unflattering));
    QCOMPARE(screenSeverity(ScreenCategory::Unflattering), 0);
}

void TstScreeningService::tokensRoundTripAndRefuseAnUnknownOne()
{
    QSet<QString> tokens;
    for (ScreenCategory category : allCategories()) {
        const QString token = screenCategoryToken(category);
        QVERIFY(!token.isEmpty());
        QVERIFY2(!tokens.contains(token), qPrintable(token));
        tokens.insert(token);
        const std::optional<ScreenCategory> back = screenCategoryFromToken(token);
        QVERIFY(back.has_value());
        QVERIFY(*back == category);
    }
    QCOMPARE(screenCategoryToken(ScreenCategory::Document), QStringLiteral("document"));
    QCOMPARE(screenCategoryToken(ScreenCategory::OtherChildren),
             QStringLiteral("other_children"));

    QVERIFY(!screenCategoryFromToken(QStringLiteral("passport")).has_value());
    QVERIFY(!screenCategoryFromToken(QStringLiteral("Document")).has_value());
    QVERIFY(!screenCategoryFromToken(QString()).has_value());

    QCOMPARE(screenOutcomeToken(ScreenOutcome::Proposed), QStringLiteral("proposed"));
    QCOMPARE(screenOutcomeToken(ScreenOutcome::HeldBack), QStringLiteral("held_back"));
    QVERIFY(screenOutcomeFromToken(QStringLiteral("proposed")) == ScreenOutcome::Proposed);
    QVERIFY(screenOutcomeFromToken(QStringLiteral("held_back")) == ScreenOutcome::HeldBack);
    // Only the exact token reads as clean.
    QVERIFY(screenOutcomeFromToken(QStringLiteral("Proposed")) == ScreenOutcome::HeldBack);
    QVERIFY(screenOutcomeFromToken(QStringLiteral("propose")) == ScreenOutcome::HeldBack);
    QVERIFY(screenOutcomeFromToken(QString()) == ScreenOutcome::HeldBack);
}

// K3. No model in the tree, so there is no input that this backend passes.
void TstScreeningService::nullBackendIsNeverReadyAndClassifiesNothing()
{
    NullScreenBackend backend;
    QVERIFY(!backend.ready());
    QVERIFY(!backend.modelKey().isComplete());

    const QVector<QByteArray> inputs = {
        QByteArray(),
        QByteArrayLiteral("\xff\xd8\xff"),
        QByteArray(4096, 'x'),
    };
    for (const QByteArray &bytes : inputs) {
        const ScreenReading reading = backend.classify(bytes);
        QVERIFY(reading.state == ScreenReadingState::CannotClassify);
        QVERIFY(reading.findings.isEmpty());
    }
}

// K3, the safety inversion the whole brief turns on.
void TstScreeningService::nullBackendHoldsEveryItemBack()
{
    NullScreenBackend backend;
    ScreeningService service(backend);
    QVERIFY(!service.ready());

    const ScreenVerdict verdict = service.screen(QByteArrayLiteral("\xff\xd8\xff"));
    QVERIFY(verdict.outcome == ScreenOutcome::HeldBack);
    QVERIFY(!verdict.classified);
    QVERIFY(!verdict.reason.has_value());
    QVERIFY(verdict.categories.isEmpty());

    QVERIFY(service.screen(QByteArray()).outcome == ScreenOutcome::HeldBack);
}

void TstScreeningService::readyBackendWithNoFindingProposes()
{
    FakeScreenBackend backend;
    backend.isReady = true;
    backend.reading = classified({});
    ScreeningService service(backend);
    QVERIFY(service.ready());

    const ScreenVerdict verdict = service.screen(QByteArrayLiteral("jpeg"));
    QVERIFY(verdict.outcome == ScreenOutcome::Proposed);
    QVERIFY(verdict.classified);
    QVERIFY(!verdict.reason.has_value());
    QVERIFY(verdict.categories.isEmpty());
}

// K7. Tier 0 alone cannot see a passport or a nude, so a not-ready backend
// never fills the Proposed column however clean its answer looks.
void TstScreeningService::unreadyBackendNeverProposes()
{
    FakeScreenBackend backend;
    backend.isReady = false;
    backend.reading = classified({});
    ScreeningService service(backend);

    const ScreenVerdict verdict = service.screen(QByteArrayLiteral("jpeg"));
    QVERIFY(verdict.outcome == ScreenOutcome::HeldBack);
    QVERIFY(verdict.classified);
    QVERIFY(verdict.categories.isEmpty());
}

// K6. Tier 0 stays not-ready, and its findings still name the reason, so PR 3
// can say "screenshot" rather than only "not screened".
void TstScreeningService::unreadyBackendStillNamesItsReason()
{
    FakeScreenBackend backend;
    backend.isReady = false;
    backend.reading = classified({ScreenCategory::Screenshot});
    ScreeningService service(backend);

    const ScreenVerdict verdict = service.screen(QByteArrayLiteral("png"));
    QVERIFY(verdict.outcome == ScreenOutcome::HeldBack);
    QVERIFY(verdict.reason.has_value());
    QVERIFY(*verdict.reason == ScreenCategory::Screenshot);
    QCOMPARE(verdict.categories.size(), 1);
}

void TstScreeningService::everySingleCategoryHoldsBack()
{
    for (ScreenCategory category : allCategories()) {
        FakeScreenBackend backend;
        backend.isReady = true;
        backend.reading = classified({category});
        ScreeningService service(backend);

        const ScreenVerdict verdict = service.screen(QByteArrayLiteral("jpeg"));
        QVERIFY2(verdict.outcome == ScreenOutcome::HeldBack,
                 qPrintable(screenCategoryToken(category)));
        QVERIFY(verdict.classified);
        QCOMPARE(verdict.categories.size(), 1);
        QVERIFY(verdict.reason.has_value());
        QVERIFY(*verdict.reason == category);
    }
}

// K5. Worst wins, and the answer does not depend on the order the backend
// happened to report the findings in.
void TstScreeningService::worstWinsOnEveryPairInBothOrders()
{
    const QVector<ScreenCategory> all = allCategories();
    for (ScreenCategory a : all) {
        for (ScreenCategory b : all) {
            if (a == b)
                continue;
            const ScreenCategory worse = screenSeverity(a) > screenSeverity(b) ? a : b;
            const ScreenVerdict verdict =
                ScreeningService::verdictFrom(classified({a, b}), true);
            const QString label = screenCategoryToken(a) + QStringLiteral("+")
                + screenCategoryToken(b);
            QCOMPARE(verdict.categories.size(), 2);
            QVERIFY(verdict.reason.has_value());
            QVERIFY2(*verdict.reason == worse, qPrintable(label));
            QVERIFY2(verdict.categories.first() == worse, qPrintable(label));
            QVERIFY(verdict.outcome == ScreenOutcome::HeldBack);
        }
    }
}

void TstScreeningService::everyFiredCategoryIsCarriedAndDeduped()
{
    QVector<ScreenCategory> fired = allCategories();
    fired.append(ScreenCategory::Document); // a second hit on one category

    const ScreenVerdict verdict = ScreeningService::verdictFrom(classified(fired), true);
    QCOMPARE(verdict.categories.size(), kScreenCategoryCount);
    QVERIFY(verdict.reason.has_value());
    QVERIFY(*verdict.reason == ScreenCategory::Nudity);
    for (int i = 1; i < verdict.categories.size(); ++i) {
        QVERIFY(screenSeverity(verdict.categories.at(i - 1))
                > screenSeverity(verdict.categories.at(i)));
    }
}

void TstScreeningService::cannotClassifyWithFindingsStillHoldsBack()
{
    ScreenReading reading;
    reading.state = ScreenReadingState::CannotClassify;
    reading.findings.append(ScreenFinding{ScreenCategory::Document, 0.5f});

    const ScreenVerdict verdict = ScreeningService::verdictFrom(reading, true);
    QVERIFY(verdict.outcome == ScreenOutcome::HeldBack);
    QVERIFY(!verdict.classified);
    QVERIFY(verdict.reason.has_value());
    QVERIFY(*verdict.reason == ScreenCategory::Document);

    // A ready backend that could not classify is still held back.
    const ScreenVerdict silent = ScreeningService::verdictFrom(ScreenReading{}, true);
    QVERIFY(silent.outcome == ScreenOutcome::HeldBack);
    QVERIFY(!silent.classified);
}

void TstScreeningService::serviceReadyMirrorsTheBackendAndPassesBytesThrough()
{
    FakeScreenBackend backend;
    ScreeningService service(backend);
    QVERIFY(!service.ready());
    backend.isReady = true;
    QVERIFY(service.ready());

    const QByteArray bytes = QByteArrayLiteral("\x89PNG\r\n\x1a\n");
    service.screen(bytes);
    QCOMPARE(backend.classifyCalls, 1);
    QCOMPARE(backend.lastImage, bytes);
}

void TstScreeningService::aModelKeyIsCompleteOnlyWithAllThreePartsAndNeverMatchesAnUnknown()
{
    // Brief 19 PR 6. A stored verdict is only as trustworthy as the key beside
    // it, so the key is strict about what counts as knowing which model ran.
    ScreenModelKey full;
    full.modelId = QStringLiteral("clip_vision_int8");
    full.modelSha256 = QString(64, QLatin1Char('a'));
    full.promptsVersion = QStringLiteral("2026.09.1");
    QVERIFY(full.isComplete());
    QVERIFY(full == full);

    // Any one part missing is not knowing.
    for (int missing = 0; missing < 3; ++missing) {
        ScreenModelKey partial = full;
        if (missing == 0)
            partial.modelId.clear();
        else if (missing == 1)
            partial.modelSha256.clear();
        else
            partial.promptsVersion.clear();
        QVERIFY(!partial.isComplete());
        QVERIFY(partial != full);
        // And not equal to itself either: two rows that both say "I do not know"
        // must not be read as agreeing.
        QVERIFY(!(partial == partial));
    }

    // Any one part different is a different model.
    for (int moved = 0; moved < 3; ++moved) {
        ScreenModelKey other = full;
        if (moved == 0)
            other.modelId = QStringLiteral("something_else");
        else if (moved == 1)
            other.modelSha256 = QString(64, QLatin1Char('b'));
        else
            other.promptsVersion = QStringLiteral("2026.09.2");
        QVERIFY(other.isComplete());
        QVERIFY(other != full);
    }

    // The default a zeroed verdict carries.
    QVERIFY(!ScreenVerdict{}.model.isComplete());
}

void TstScreeningService::anUnreadyServiceNamesNoModelHoweverLoudlyTheBackendNamesOne()
{
    // Review round 1. The verdict cache decides on the key alone, so the key
    // has to carry readiness with it or the two answers can disagree. Leaving
    // that to each backend's good manners is a rule in prose: OnnxScreenBackend
    // keeps it, and the next backend - one whose weights were deleted after it
    // read their sha, say - has nothing stopping it naming a model it can no
    // longer run. The service is the K7 mirror, so it owns the coupling.
    FakeScreenBackend backend;
    backend.key.modelId = QStringLiteral("clip_vision_int8");
    backend.key.modelSha256 = QString(64, QLatin1Char('a'));
    backend.key.promptsVersion = QStringLiteral("2026.09.1");
    ScreeningService service(backend);

    QVERIFY(!service.ready());
    QVERIFY(!service.modelKey().isComplete());
    QCOMPARE(service.modelKey().modelId, QString());

    backend.isReady = true;
    QVERIFY(service.modelKey().isComplete());
    QCOMPARE(service.modelKey().modelSha256, backend.key.modelSha256);
}

QTEST_MAIN(TstScreeningService)
#include "tst_screening_service.moc"
