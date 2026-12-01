#include "TpNoModalDialogs.h"

#include <QtTest>

#include "capture/CaptureIndex.h"
#include "capture/MediaSource.h"

namespace {

class BareSource final : public MediaSource
{
public:
    bool permitted(MediaKind) const override { return false; }
    bool start(MediaKind) override { return false; }
    bool stop(MediaTake *) override { return false; }
    bool captureStill(MediaTake *) override { return false; }
    double level() const override { return 0; }
    bool pendingStop() const override { return false; }
    bool takePending(MediaTake *) override { return false; }
};

class BareIndex final : public CaptureIndex
{
public:
    bool append(const CaptureRecord &) override { return false; }
    bool appendClock(const ClockObservation &) override { return false; }
    bool commitFile(CaptureRecord, const QByteArray &, const QByteArray &,
                    const QString &, const ClockObservation &) override { return false; }
    QVector<ClockObservation> listClocks() const override { return {}; }
    QVector<CaptureRecord> listVisible() const override { return {}; }
    QVector<CaptureRecord> listTrash() const override { return {}; }
    CaptureRecord get(const QString &) const override { return {}; }
    bool setCaption(const QString &, const QString &) override { return false; }
    bool setTranscript(const QString &, const QString &) override { return false; }
    bool setScreenVerdict(const QString &, const ScreenVerdict &) override { return false; }
    bool confirmTrash(const QString &) override { return false; }
    bool restore(const QString &) override { return false; }
    int purgeExpired() override { return 0; }
    bool ingestRemote(const CaptureRecord &, const QByteArray &) override { return false; }
    bool canPromote(const QString &) const override { return false; }
};

} // namespace

class TstBaseDefaults : public QObject
{
    Q_OBJECT

private slots:
    void aSourceKeepsTheDefaultVerbs();
    void anIndexKeepsTheDefaultWriters();
};

void TstBaseDefaults::aSourceKeepsTheDefaultVerbs()
{
    BareSource source;
    QCOMPARE(source.requestPermission(MediaKind::Photo), false);
    QCOMPARE(source.preview(MediaKind::Video), false);
    source.setVideoOutput(nullptr);
    source.setQuality(QString());
    source.setFacing(QStringLiteral("front"));
    QCOMPARE(source.sample().durationMs, 0);
    source.abort();
    QCOMPARE(source.retryStill(), false);
}

void TstBaseDefaults::anIndexKeepsTheDefaultWriters()
{
    BareIndex index;
    QCOMPARE(index.repairSidewaysLandscapes(), 0);
    QCOMPARE(index.fillEmptyPlaces(1.0, 2.0, QStringLiteral("Halifax")), 0);
    QCOMPARE(index.setBackupState(QStringLiteral("id"), QStringLiteral("sent")), false);
    QCOMPARE(index.mediaRoot(), QString());
    QCOMPARE(index.isProtected(QStringLiteral("id")), false);
    QCOMPARE(index.tombstones().size(), 0);
    QCOMPARE(index.conflicts().size(), 0);
    QCOMPARE(index.setScreenVerdicts({}), 0);
    QCOMPARE(index.setBackupStates({}), 0);
}

QTEST_MAIN(TstBaseDefaults)
#include "tst_base_defaults.moc"
