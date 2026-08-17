// EyeState: fake model only. Nothing is hidden.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QTimeZone>

#include "DayBinder.h"
#include "EyeState.h"
#include "FakeEyeState.h"
#include "FrameScore.h"
#include "LibraryScanner.h"
#include "ScanState.h"

class TstEyeState : public QObject
{
    Q_OBJECT

private slots:
    void closedLosesToOpenEvenIfLessSharp();
    void allClosedStillSuggests();
    void noFaceFallsToStage2();
    void noPathRemovesAFrame();
    void productionIsNoOpAndNamesOcec();
    void ctestNeverLoadsOcec();
};

namespace {

QDateTime t0()
{
    return QDateTime(QDate(2026, 9, 27), QTime(12, 0, 0), QTimeZone::UTC);
}

LibraryItem photo(const QString &id, const QByteArray &hash, qint64 bytes)
{
    LibraryItem it;
    it.itemId = id;
    it.filename = id + QStringLiteral(".jpg");
    it.mime = QStringLiteral("image/jpeg");
    it.hashBits = hash;
    it.byteSize = bytes;
    it.bytes = QByteArray(int(bytes), char('p'));
    it.generationAdded = 10;
    it.instant.mtimeMs = t0().toMSecsSinceEpoch();
    it.instant.dateTimeOriginal = QStringLiteral("2026:09:27 12:00:00");
    it.instant.offsetTimeOriginal = QStringLiteral("+00:00");
    return it;
}

} // namespace

void TstEyeState::closedLosesToOpenEvenIfLessSharp()
{
    FakeEyeState eyes;
    eyes.scripted.insert(QStringLiteral("closed"), EyeResult::Closed);
    eyes.scripted.insert(QStringLiteral("open"), EyeResult::Open);
    const QByteArray base(32, char(0x44));
    LibraryItem closed = photo(QStringLiteral("closed"), base, 9000);
    LibraryItem open = photo(QStringLiteral("open"), base, 1000);
    open.instant.mtimeMs = t0().addSecs(-2).toMSecsSinceEpoch();
    ScanState state;
    ScanContext ctx;
    ctx.state = &state;
    ctx.eyes = &eyes;
    QVector<LibraryItem> offered;
    const QVector<ScanProposal> props = buildProposals({closed, open}, ctx, &offered);
    QCOMPARE(props.size(), 1);
    QCOMPARE(props.at(0).suggestedId, QStringLiteral("open"));
    QCOMPARE(props.at(0).groupMemberIds.size(), 2);
    QVERIFY(props.at(0).groupMemberIds.contains(QStringLiteral("closed")));
}

void TstEyeState::allClosedStillSuggests()
{
    FakeEyeState eyes;
    eyes.scripted.insert(QStringLiteral("a"), EyeResult::Closed);
    eyes.scripted.insert(QStringLiteral("b"), EyeResult::Closed);
    const QByteArray base(32, char(0x45));
    ScanState state;
    ScanContext ctx;
    ctx.state = &state;
    ctx.eyes = &eyes;
    QVector<LibraryItem> offered;
    const QVector<ScanProposal> props =
        buildProposals({photo(QStringLiteral("a"), base, 2000),
                        photo(QStringLiteral("b"), base, 3000)},
                       ctx, &offered);
    QCOMPARE(props.size(), 1);
    QVERIFY(!props.at(0).suggestedId.isEmpty());
    QCOMPARE(props.at(0).groupMemberIds.size(), 2);
}

void TstEyeState::noFaceFallsToStage2()
{
    FakeEyeState eyes;
    const QByteArray base(32, char(0x46));
    ScanState state;
    ScanContext ctx;
    ctx.state = &state;
    ctx.eyes = &eyes;
    QVector<LibraryItem> offered;
    const QVector<ScanProposal> props =
        buildProposals({photo(QStringLiteral("small"), base, 1000),
                        photo(QStringLiteral("big"), base, 4000)},
                       ctx, &offered);
    QCOMPARE(props.size(), 1);
    QCOMPARE(props.at(0).suggestedId, QStringLiteral("big"));
}

void TstEyeState::noPathRemovesAFrame()
{
    QFile f(QStringLiteral(TP_CLIENT_ROOT "/src/capture/EyeState.cpp"));
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray text = f.readAll();
    QVERIFY(!text.contains("remove"));
    QVERIFY(!text.contains("hide"));
    QVERIFY(!text.contains("trash"));
    QVERIFY(!text.contains("Ort"));
    QVERIFY(!text.contains("onnxruntime"));
    QVERIFY(text.contains("ocec.onnx"));
}

void TstEyeState::productionIsNoOpAndNamesOcec()
{
    EyeState eyes;
    QCOMPARE(eyes.classify(QStringLiteral("x"), QImage()), EyeResult::NoFace);
    QCOMPARE(EyeState::ocecModelPath(), QStringLiteral("assets/models/ocec.onnx"));
    QVERIFY(QFile::exists(QStringLiteral(TP_CLIENT_ROOT "/assets/models/ocec.onnx")));
}

void TstEyeState::ctestNeverLoadsOcec()
{
    FakeEyeState fake;
    QImage img(8, 8, QImage::Format_RGB32);
    img.fill(Qt::black);
    QCOMPARE(fake.classify(QStringLiteral("none"), img), EyeResult::NoFace);
    QCOMPARE(fake.classifyCount, 1);
}

QTEST_MAIN(TstEyeState)
#include "tst_eye_state.moc"
