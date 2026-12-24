// Offsite backup RED. Decided 2026-08-15, product-spec §14.6, app-spec §3.5,
// TDD-01 C27/D26: each traveler's memories back up to that traveler's own
// Google Drive. Google Photos is not a destination. Decline is allowed and
// never falls back to another person's account. The space report informs and
// does not block. encrypt defaults off. The OAuth token is never stored on
// the backup target; only a token_ref is. Photo, video, and voice taken in
// the app are included. A file that does not fit the reported free space is
// pending_too_large and kept on the device. No target leaves every row
// local_only. The DriveBackupController type does not exist yet: this file is
// the red step and must not compile until the exporter grows the type.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QSignalSpy>
#include <QDir>
#include <QFile>
#include <QIODevice>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QVector>

#include "capture/CaptureIndex.h"
#include "backup/DriveBackupController.h"
#include "capture/DriveTransport.h"
#include "fake/FakeCaptureIndex.h"
#include "store/FileKeyValueStore.h"
#include "JsonFileStore.h"
#include "support/DriveSeed.h"

namespace {

const char kRawToken[] = "ya29.raw-oauth-secret";

/// Test double for the Drive wire. Records what the controller asked to put
/// where, so the per-scope isolation and token laws are checkable.
class FakeDriveTransport : public DriveTransport
{
public:
    struct Put {
        QString scopeId;
        QString accountId;
        QString folderId;
        QString rowId;
        QByteArray bytes;
    };

    qint64 freeQuota{5LL * 1024 * 1024 * 1024};
    QVector<Put> puts;

    bool putShouldFail{false};

    bool putFile(const DriveBackupTarget &target,
                 const CaptureRecord &row,
                 const QByteArray &bytes) override
    {
        puts.append({target.scopeId, target.accountId, target.folderId,
                     row.id, bytes});
        return !putShouldFail;
    }

    qint64 freeBytes(const DriveBackupTarget &target) override
    {
        return freeQuota;
    }
};

struct Harness {
    QTemporaryDir tmp;
    FakeCaptureIndex index;
    FileKeyValueStore kv{QDir(tmp.path()).filePath(QStringLiteral("secrets.json"))};
    kvp::auth::KeyValueSecretStore secrets{kv};
    FakeDriveTransport transport;
    DriveBackupController backup{&index, tmp.path(), secrets};

    Harness()
    {
        index.root = QDir(tmp.path()).filePath(QStringLiteral("captures"));
        backup.setTransport(&transport);
    }

    bool seed(const QString &kind, const QString &id,
              const QString &scopeId, qint64 byteCount)
    {
        return tptest::seedLocalCapture(index, kind, id, scopeId, byteCount);
    }

    QString mediaPath(const CaptureRecord &row) const
    {
        return QDir(index.root).filePath(row.path);
    }
};

} // namespace

class TstDriveBackup : public QObject
{
    Q_OBJECT

private slots:
    void eachScopeBacksUpToItsOwnDrive();
    void googlePhotosIsNeverADestination();
    void declineKeepsRowsLocalAndNeverFallsBack();
    void encryptDefaultsOff();
    void tokenRefNeverTheToken();
    void spaceReportInformsDoesNotBlock();
    void fileTooLargeIsPendingTooLargeAndKept();
    void noTargetLeavesEveryRowLocalOnly();
    void inAppPhotosVideoAndVoiceAreIncluded();
    void drainPersistsUploadedStateToIndex();
    void drainPersistsPendingTooLargeStateToIndex();
    void forcedPutFalseKeepsBytesAndMarksIndexFailed();
    void newControllerOnTheSameRootReloadsTargetAndDeclined();
    void nullSecretStoreFailsConnectTarget();
    void storedSecretIsTheStringConnectTargetWasGiven();
    void persistedTargetsFileHasNoTokenField();
    void declinedRowDoesNotDropTheNonDeclinedTarget();
    void startPassSendsThroughPutFileLater();
    void noteGrantRevokedClearsTokenAndTargetButNotDeclined();
    void emptyScopeMatchesOnlyTheSoleNonDeclinedTarget();
    void theBaseReaderReportsAMissingFile();
    void basePutFileLaterRefusesEmptyFolderId();
    void emptyScopeOrTokenIsNotATarget();
    void anEmptyRevokeChangesNothing();
    void aDeclinedScopeReportsNoSpace();
    void refreshFreeWithoutAWireCachesUnknown();
    void startPassMarksAFileThatDoesNotFit();
    void emptyPassUploadsRowsOfTheResolvedScope();
    void aSecondDrainSkipsWhatAlreadyUploaded();
    void drainWithoutAWireLeavesTheRowPending();
    void aRefusedSaveMarksTheReturnedRowsFailed();
    void asyncQuotaAndDeferredUploadNotifyBackupChanged();
};

void TstDriveBackup::eachScopeBacksUpToItsOwnDrive()
{
    Harness h;
    QVERIFY(h.backup.connectTarget(QStringLiteral("scope_kelby"),
                                   QStringLiteral("google_drive"),
                                   QStringLiteral("acct_kelby"),
                                   QStringLiteral("folder_kelby"),
                                   QLatin1String(kRawToken)));
    QVERIFY(h.backup.connectTarget(QStringLiteral("scope_dawn"),
                                   QStringLiteral("google_drive"),
                                   QStringLiteral("acct_dawn"),
                                   QStringLiteral("folder_dawn"),
                                   QLatin1String(kRawToken)));
    QVERIFY(h.seed(QStringLiteral("photo"), QStringLiteral("row_k1"),
                   QStringLiteral("scope_kelby"), 40));
    QVERIFY(h.seed(QStringLiteral("photo"), QStringLiteral("row_d1"),
                   QStringLiteral("scope_dawn"), 40));

    h.backup.drain(QStringLiteral("scope_kelby"));
    h.backup.drain(QStringLiteral("scope_dawn"));

    QCOMPARE(h.transport.puts.size(), 2);
    for (const FakeDriveTransport::Put &put : h.transport.puts) {
        if (put.rowId == QStringLiteral("row_k1")) {
            QCOMPARE(put.scopeId, QStringLiteral("scope_kelby"));
            QCOMPARE(put.accountId, QStringLiteral("acct_kelby"));
            QCOMPARE(put.folderId, QStringLiteral("folder_kelby"));
        } else if (put.rowId == QStringLiteral("row_d1")) {
            QCOMPARE(put.scopeId, QStringLiteral("scope_dawn"));
            QCOMPARE(put.accountId, QStringLiteral("acct_dawn"));
            QCOMPARE(put.folderId, QStringLiteral("folder_dawn"));
        } else {
            QFAIL("a row was sent to a scope it does not belong to");
        }
    }
}

void TstDriveBackup::googlePhotosIsNeverADestination()
{
    Harness h;
    // Google Drive and Google Photos are two different products
    // (product-spec §14.6). A photos account is refused as a destination.
    QVERIFY(!h.backup.connectTarget(QStringLiteral("scope_d"),
                                    QStringLiteral("google_photos"),
                                    QStringLiteral("acct_d"),
                                    QStringLiteral("folder_d"),
                                    QLatin1String(kRawToken)));
    QVERIFY(!h.backup.hasTarget(QStringLiteral("scope_d")));

    QVERIFY(h.backup.connectTarget(QStringLiteral("scope_d"),
                                   QStringLiteral("google_drive"),
                                   QStringLiteral("acct_d"),
                                   QStringLiteral("folder_d"),
                                   QLatin1String(kRawToken)));
    const DriveBackupTarget target = h.backup.targetFor(QStringLiteral("scope_d"));
    QCOMPARE(target.provider, QStringLiteral("google_drive"));
    QCOMPARE(target.toJson().value(QStringLiteral("provider")).toString(),
             QStringLiteral("google_drive"));
}

void TstDriveBackup::declineKeepsRowsLocalAndNeverFallsBack()
{
    Harness h;
    // Kelby connected his own account; Dawn declines the offer (D26). Dawn's
    // rows must not fall back to Kelby's account, ever.
    QVERIFY(h.backup.connectTarget(QStringLiteral("scope_kelby"),
                                   QStringLiteral("google_drive"),
                                   QStringLiteral("acct_kelby"),
                                   QStringLiteral("folder_kelby"),
                                   QLatin1String(kRawToken)));
    h.backup.decline(QStringLiteral("scope_dawn"));
    QVERIFY(h.backup.declined(QStringLiteral("scope_dawn")));
    QVERIFY(!h.backup.hasTarget(QStringLiteral("scope_dawn")));
    QVERIFY(h.seed(QStringLiteral("photo"), QStringLiteral("row_d1"),
                   QStringLiteral("scope_dawn"), 40));

    const QVector<CaptureRecord> out =
        h.backup.drain(QStringLiteral("scope_dawn"));

    QCOMPARE(h.transport.puts.size(), 0);
    QCOMPARE(out.size(), 1);
    QCOMPARE(out.at(0).backup, QStringLiteral("local_only"));
    // No offsite copy: the file stays on the device.
    QVERIFY(QFile::exists(h.mediaPath(out.at(0))));
}

void TstDriveBackup::encryptDefaultsOff()
{
    Harness h;
    // Encryption is a separate choice and off by default (app-spec §3.5).
    QVERIFY(h.backup.connectTarget(QStringLiteral("scope_d"),
                                   QStringLiteral("google_drive"),
                                   QStringLiteral("acct_d"),
                                   QStringLiteral("folder_d"),
                                   QLatin1String(kRawToken)));
    const DriveBackupTarget target = h.backup.targetFor(QStringLiteral("scope_d"));
    QVERIFY(!target.encrypt);
    QVERIFY(target.keyRef.isEmpty());
    QCOMPARE(target.toJson().value(QStringLiteral("encrypt")).toBool(), false);
}

void TstDriveBackup::tokenRefNeverTheToken()
{
    Harness h;
    // TDD-01 C27 / access-control-contract:340: token_ref is a reference to
    // the stored OAuth token and never the token.
    QVERIFY(h.backup.connectTarget(QStringLiteral("scope_d"),
                                   QStringLiteral("google_drive"),
                                   QStringLiteral("acct_d"),
                                   QStringLiteral("folder_d"),
                                   QLatin1String(kRawToken)));
    const DriveBackupTarget target = h.backup.targetFor(QStringLiteral("scope_d"));
    QVERIFY(!target.tokenRef.isEmpty());
    QVERIFY(target.tokenRef != QLatin1String(kRawToken));
    const QJsonObject row = target.toJson();
    QVERIFY(row.contains(QStringLiteral("token_ref")));
    QVERIFY(row.value(QStringLiteral("token_ref")).toString()
            != QLatin1String(kRawToken));
    const QByteArray serialized = QJsonDocument(row).toJson();
    QVERIFY(!serialized.contains(kRawToken));
}

void TstDriveBackup::spaceReportInformsDoesNotBlock()
{
    Harness h;
    QVERIFY(h.backup.connectTarget(QStringLiteral("scope_d"),
                                   QStringLiteral("google_drive"),
                                   QStringLiteral("acct_d"),
                                   QStringLiteral("folder_d"),
                                   QLatin1String(kRawToken)));
    QVERIFY(h.seed(QStringLiteral("photo"), QStringLiteral("row_small"),
                   QStringLiteral("scope_d"), 40));
    QVERIFY(h.seed(QStringLiteral("video"), QStringLiteral("row_big"),
                   QStringLiteral("scope_d"), 200));
    h.transport.freeQuota = 150;
    // The report reads only the cache, so the test fills it first.
    h.backup.refreshFree(QStringLiteral("scope_d"));

    const DriveSpaceReport report =
        h.backup.spaceReport(QStringLiteral("scope_d"));
    QCOMPARE(report.neededBytes, qint64(240));
    QCOMPARE(report.freeBytes, qint64(150));
    QVERIFY(!report.fits);

    // Information, not a gate (app-spec §3.5): the shortfall blocks nothing.
    // The pass still runs and the file that fits still goes up.
    h.backup.drain(QStringLiteral("scope_d"));
    QCOMPARE(h.transport.puts.size(), 1);
    QCOMPARE(h.transport.puts.at(0).rowId, QStringLiteral("row_small"));
}

void TstDriveBackup::fileTooLargeIsPendingTooLargeAndKept()
{
    Harness h;
    QVERIFY(h.backup.connectTarget(QStringLiteral("scope_d"),
                                   QStringLiteral("google_drive"),
                                   QStringLiteral("acct_d"),
                                   QStringLiteral("folder_d"),
                                   QLatin1String(kRawToken)));
    QVERIFY(h.seed(QStringLiteral("video"), QStringLiteral("row_big"),
                   QStringLiteral("scope_d"), 200));
    h.transport.freeQuota = 150;

    const QVector<CaptureRecord> out =
        h.backup.drain(QStringLiteral("scope_d"));

    QCOMPARE(out.size(), 1);
    QCOMPARE(out.at(0).backup, QStringLiteral("pending_too_large"));
    QCOMPARE(h.transport.puts.size(), 0);
    // Kelby's ruling (product-spec §14.6): no room means the phone keeps it.
    QFile kept(h.mediaPath(out.at(0)));
    QVERIFY(kept.open(QIODevice::ReadOnly));
    QCOMPARE(kept.size(), qint64(200));
}

void TstDriveBackup::noTargetLeavesEveryRowLocalOnly()
{
    Harness h;
    QVERIFY(h.seed(QStringLiteral("photo"), QStringLiteral("row_p"),
                   QStringLiteral("scope_d"), 40));
    QVERIFY(h.seed(QStringLiteral("voice"), QStringLiteral("row_v"),
                   QStringLiteral("scope_d"), 30));

    const QVector<CaptureRecord> out =
        h.backup.drain(QStringLiteral("scope_d"));

    QCOMPARE(out.size(), 2);
    for (const CaptureRecord &row : out)
        QCOMPARE(row.backup, QStringLiteral("local_only"));
    QCOMPARE(h.transport.puts.size(), 0);
}

void TstDriveBackup::inAppPhotosVideoAndVoiceAreIncluded()
{
    Harness h;
    QVERIFY(h.backup.connectTarget(QStringLiteral("scope_d"),
                                   QStringLiteral("google_drive"),
                                   QStringLiteral("acct_d"),
                                   QStringLiteral("folder_d"),
                                   QLatin1String(kRawToken)));
    QVERIFY(h.seed(QStringLiteral("photo"), QStringLiteral("row_p"),
                   QStringLiteral("scope_d"), 40));
    QVERIFY(h.seed(QStringLiteral("video"), QStringLiteral("row_v"),
                   QStringLiteral("scope_d"), 200));
    QVERIFY(h.seed(QStringLiteral("voice"), QStringLiteral("row_a"),
                   QStringLiteral("scope_d"), 30));

    const QVector<CaptureRecord> out =
        h.backup.drain(QStringLiteral("scope_d"));

    QCOMPARE(out.size(), 3);
    QCOMPARE(h.transport.puts.size(), 3);
    for (const CaptureRecord &row : out)
        QCOMPARE(row.backup, QStringLiteral("uploaded"));
    int photos = 0;
    int videos = 0;
    int voices = 0;
    for (const FakeDriveTransport::Put &put : h.transport.puts) {
        if (put.rowId == QStringLiteral("row_p"))
            ++photos;
        if (put.rowId == QStringLiteral("row_v"))
            ++videos;
        if (put.rowId == QStringLiteral("row_a"))
            ++voices;
    }
    QCOMPARE(photos, 1);
    QCOMPARE(videos, 1);
    QCOMPARE(voices, 1);
}

void TstDriveBackup::drainPersistsUploadedStateToIndex()
{
    Harness h;
    QVERIFY(h.backup.connectTarget(QStringLiteral("scope_d"),
                                   QStringLiteral("google_drive"),
                                   QStringLiteral("acct_d"),
                                   QStringLiteral("folder_d"),
                                   QLatin1String(kRawToken)));
    QVERIFY(h.seed(QStringLiteral("photo"), QStringLiteral("row_p"),
                   QStringLiteral("scope_d"), 40));

    h.backup.drain(QStringLiteral("scope_d"));

    QCOMPARE(h.index.get(QStringLiteral("row_p")).backup,
             QStringLiteral("uploaded"));
}

void TstDriveBackup::drainPersistsPendingTooLargeStateToIndex()
{
    Harness h;
    QVERIFY(h.backup.connectTarget(QStringLiteral("scope_d"),
                                   QStringLiteral("google_drive"),
                                   QStringLiteral("acct_d"),
                                   QStringLiteral("folder_d"),
                                   QLatin1String(kRawToken)));
    QVERIFY(h.seed(QStringLiteral("video"), QStringLiteral("row_big"),
                   QStringLiteral("scope_d"), 200));
    h.transport.freeQuota = 150;

    h.backup.drain(QStringLiteral("scope_d"));

    QCOMPARE(h.index.get(QStringLiteral("row_big")).backup,
             QStringLiteral("pending_too_large"));
    QCOMPARE(h.transport.puts.size(), 0);
}

void TstDriveBackup::forcedPutFalseKeepsBytesAndMarksIndexFailed()
{
    Harness h;
    QVERIFY(h.backup.connectTarget(QStringLiteral("scope_d"),
                                   QStringLiteral("google_drive"),
                                   QStringLiteral("acct_d"),
                                   QStringLiteral("folder_d"),
                                   QLatin1String(kRawToken)));
    QVERIFY(h.seed(QStringLiteral("photo"), QStringLiteral("row_p"),
                   QStringLiteral("scope_d"), 40));
    h.transport.putShouldFail = true;

    const QVector<CaptureRecord> out =
        h.backup.drain(QStringLiteral("scope_d"));

    QCOMPARE(out.size(), 1);
    QCOMPARE(out.at(0).backup, QStringLiteral("failed"));
    QCOMPARE(h.index.get(QStringLiteral("row_p")).backup,
             QStringLiteral("failed"));
    // The phone file is the original: a copy that failed leaves it exactly
    // where it was, byte for byte.
    QFile kept(h.mediaPath(out.at(0)));
    QVERIFY(kept.open(QIODevice::ReadOnly));
    QCOMPARE(kept.size(), qint64(40));
    QCOMPARE(kept.readAll(), QByteArray(40, 'x'));
}

void TstDriveBackup::newControllerOnTheSameRootReloadsTargetAndDeclined()
{
    Harness h;
    QVERIFY(h.backup.connectTarget(QStringLiteral("scope_kelby"),
                                 QStringLiteral("google_drive"),
                                 QStringLiteral("acct_kelby"),
                                 QStringLiteral("folder_kelby"),
                                 QLatin1String(kRawToken)));
    h.backup.decline(QStringLiteral("scope_dawn"));

    // A fresh controller on the same root reads the target and the decline back
    // off disk - hasTarget and declined survive the process boundary.
    DriveBackupController reloaded(&h.index, h.tmp.path(), h.secrets);
    QVERIFY(reloaded.hasTarget(QStringLiteral("scope_kelby")));
    QVERIFY(reloaded.declined(QStringLiteral("scope_dawn")));
    QCOMPARE(reloaded.targetFor(QStringLiteral("scope_kelby")).accountId,
             QStringLiteral("acct_kelby"));
    QCOMPARE(reloaded.targetFor(QStringLiteral("scope_kelby")).folderId,
             QStringLiteral("folder_kelby"));
}

void TstDriveBackup::nullSecretStoreFailsConnectTarget()
{
    Harness h;
    kvp::auth::NullSecretStore nullStore;
    DriveBackupController c(&h.index, h.tmp.path(), nullStore);
    QVERIFY(!c.connectTarget(QStringLiteral("scope_d"),
                              QStringLiteral("google_drive"),
                              QStringLiteral("acct_d"),
                              QStringLiteral("folder_d"),
                               QLatin1String(kRawToken)));
    QVERIFY(!c.hasTarget(QStringLiteral("scope_d")));
}

void TstDriveBackup::storedSecretIsTheStringConnectTargetWasGiven()
{
    Harness h;
    QVERIFY(h.backup.connectTarget(QStringLiteral("scope_d"),
                                  QStringLiteral("google_drive"),
                                  QStringLiteral("acct_d"),
                                  QStringLiteral("folder_d"),
                                  QLatin1String(kRawToken)));
    const DriveBackupTarget target =
        h.backup.targetFor(QStringLiteral("scope_d"));
    QVERIFY(!target.tokenRef.isEmpty());
    const auto got = h.secrets.secret(target.tokenRef);
    QVERIFY(got.ok());
    QCOMPARE(got.value(), QLatin1String(kRawToken));
}

void TstDriveBackup::persistedTargetsFileHasNoTokenField()
{
    Harness h;
    QVERIFY(h.backup.connectTarget(QStringLiteral("scope_d"),
                                  QStringLiteral("google_drive"),
                                  QStringLiteral("acct_d"),
                                  QStringLiteral("folder_d"),
                                  QLatin1String(kRawToken)));
    QFile f(QDir(h.tmp.path()).filePath(QStringLiteral("targets.json")));
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray serialized = f.readAll();
    QVERIFY(!serialized.contains(kRawToken));
    const QJsonObject doc = QJsonDocument::fromJson(serialized).object();
    QVERIFY(doc.contains(QStringLiteral("scope_d")));
    // A connected row is a target, not a decline: no raw token, and no "declined".
    QVERIFY(!doc.value(QStringLiteral("scope_d")).toObject().contains("declined"));
}

void TstDriveBackup::startPassSendsThroughPutFileLater()
{
    Harness h;
    QVERIFY(h.backup.connectTarget(QStringLiteral("scope_d"),
                                   QStringLiteral("google_drive"),
                                   QStringLiteral("acct_d"),
                                   QStringLiteral("folder_d"),
                                   QLatin1String(kRawToken)));
    QVERIFY(h.seed(QStringLiteral("photo"), QStringLiteral("row_p"),
                   QStringLiteral("scope_d"), 40));

    h.backup.startPass(QStringLiteral("scope_d"));

    // The pass ran one put per pending row through the wire's putFileLater.
    QCOMPARE(h.transport.puts.size(), 1);
    QCOMPARE(h.transport.puts.at(0).rowId, QStringLiteral("row_p"));
    QCOMPARE(h.transport.puts.at(0).scopeId, QStringLiteral("scope_d"));
    QCOMPARE(h.index.get(QStringLiteral("row_p")).backup,
             QStringLiteral("uploaded"));
}

void TstDriveBackup::noteGrantRevokedClearsTokenAndTargetButNotDeclined()
{
    Harness h;
    QVERIFY(h.backup.connectTarget(QStringLiteral("scope_d"),
                                   QStringLiteral("google_drive"),
                                   QStringLiteral("acct_d"),
                                   QStringLiteral("folder_d"),
                                   QLatin1String(kRawToken)));
    QVERIFY(h.backup.hasTarget(QStringLiteral("scope_d")));

    h.backup.noteGrantRevoked(QStringLiteral("scope_d"));

    QVERIFY(!h.backup.hasTarget(QStringLiteral("scope_d")));
    // Not declined: the traveler just needs to consent again.
    QVERIFY(!h.backup.declined(QStringLiteral("scope_d")));
    const DriveBackupTarget gone =
        h.backup.targetFor(QStringLiteral("scope_d"));
    QVERIFY(gone.tokenRef.isEmpty());
}

void TstDriveBackup::emptyScopeMatchesOnlyTheSoleNonDeclinedTarget()
{
    Harness h;
    QVERIFY(!h.backup.hasTarget(QString()));

    // Two targets: an empty scope matches neither.
    QVERIFY(h.backup.connectTarget(QStringLiteral("scope_a"),
                                   QStringLiteral("google_drive"),
                                   QStringLiteral("acct_a"),
                                   QStringLiteral("folder_a"),
                                   QLatin1String(kRawToken)));
    QVERIFY(h.backup.connectTarget(QStringLiteral("scope_b"),
                                   QStringLiteral("google_drive"),
                                   QStringLiteral("acct_b"),
                                   QStringLiteral("folder_b"),
                                   QLatin1String(kRawToken)));
    QVERIFY(!h.backup.hasTarget(QString()));

    // One non-declined target: empty scope matches it.
    h.backup.decline(QStringLiteral("scope_a"));
    QVERIFY(h.backup.hasTarget(QString()));
    QCOMPARE(h.backup.targetFor(QString()).scopeId, QStringLiteral("scope_b"));
}

void TstDriveBackup::theBaseReaderReportsAMissingFile()
{
    Harness h;
    bool called = false;
    bool opened = true;
    h.transport.DriveTransport::putFileLater(
        {}, {}, QStringLiteral("C:/no/such/tripplanner-backup.dat"),
        [&](bool ok) {
            called = true;
            opened = ok;
        });
    QVERIFY(called);
    QVERIFY(!opened);
}

void TstDriveBackup::basePutFileLaterRefusesEmptyFolderId()
{
    Harness h;
    const QString path = QDir(h.tmp.path()).filePath(QStringLiteral("capture.bin"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write("CAPTUREBYTES", 12), qint64(12));
    file.close();

    CaptureRecord row;
    row.id = QStringLiteral("row_1");
    row.mime = QStringLiteral("image/jpeg");

    const auto run = [&](const QString &folderId, bool expectUploaded) {
        DriveBackupTarget target;
        target.scopeId = QStringLiteral("scope_d");
        target.accountId = QStringLiteral("acct_d");
        target.folderId = folderId;
        bool called = false;
        bool uploaded = !expectUploaded;
        h.transport.putFileLater(target, row, path, [&](bool ok) {
            called = true;
            uploaded = ok;
        });
        QVERIFY(called);
        QCOMPARE(uploaded, expectUploaded);
    };

    run(QString(), false);
    if (QTest::currentTestFailed())
        return;
    QVERIFY(h.transport.puts.isEmpty());

    run(QStringLiteral("   "), false);
    if (QTest::currentTestFailed())
        return;
    QVERIFY(h.transport.puts.isEmpty());

    run(QStringLiteral("folder_d"), true);
    QCOMPARE(h.transport.puts.size(), 1);
    QCOMPARE(h.transport.puts.at(0).rowId, QStringLiteral("row_1"));
    QCOMPARE(h.transport.puts.at(0).folderId, QStringLiteral("folder_d"));
}

void TstDriveBackup::emptyScopeOrTokenIsNotATarget()
{
    Harness h;
    QVERIFY(!h.backup.connectTarget(QString(), QStringLiteral("google_drive"),
                                    QStringLiteral("acct"), QStringLiteral("folder"),
                                    QLatin1String(kRawToken)));
    QVERIFY(!h.backup.connectTarget(QStringLiteral("scope_d"), QStringLiteral("google_drive"),
                                    QStringLiteral("acct"), QStringLiteral("folder"),
                                    QString()));
    QVERIFY(!h.backup.hasTarget(QStringLiteral("scope_d")));
}

void TstDriveBackup::anEmptyRevokeChangesNothing()
{
    Harness h;
    QVERIFY(h.backup.connectTarget(QStringLiteral("scope_d"),
                                   QStringLiteral("google_drive"),
                                   QStringLiteral("acct_d"),
                                   QStringLiteral("folder_d"),
                                   QLatin1String(kRawToken)));
    h.backup.noteGrantRevoked(QString());
    QVERIFY(h.backup.hasTarget(QStringLiteral("scope_d")));
}

void TstDriveBackup::aDeclinedScopeReportsNoSpace()
{
    Harness h;
    QVERIFY(h.backup.connectTarget(QStringLiteral("scope_d"),
                                   QStringLiteral("google_drive"),
                                   QStringLiteral("acct_d"),
                                   QStringLiteral("folder_d"),
                                   QLatin1String(kRawToken)));
    h.backup.decline(QStringLiteral("scope_d"));
    const DriveSpaceReport report = h.backup.spaceReport(QStringLiteral("scope_d"));
    QCOMPARE(report.freeBytes, qint64(0));
    QVERIFY(!report.fits);
}

void TstDriveBackup::refreshFreeWithoutAWireCachesUnknown()
{
    Harness h;
    QVERIFY(h.backup.connectTarget(QStringLiteral("scope_d"),
                                   QStringLiteral("google_drive"),
                                   QStringLiteral("acct_d"),
                                   QStringLiteral("folder_d"),
                                   QLatin1String(kRawToken)));
    h.backup.setTransport(nullptr);
    h.backup.refreshFree(QStringLiteral("scope_d"));
    QCOMPARE(h.backup.queryFreeBytes(QStringLiteral("scope_d")), qint64(-1));
}

void TstDriveBackup::startPassMarksAFileThatDoesNotFit()
{
    Harness h;
    QVERIFY(h.backup.connectTarget(QStringLiteral("scope_d"),
                                   QStringLiteral("google_drive"),
                                   QStringLiteral("acct_d"),
                                   QStringLiteral("folder_d"),
                                   QLatin1String(kRawToken)));
    QVERIFY(h.seed(QStringLiteral("video"), QStringLiteral("row_big"),
                   QStringLiteral("scope_d"), 200));
    h.transport.freeQuota = 10;
    h.backup.startPass(QStringLiteral("scope_d"));
    QCOMPARE(h.index.get(QStringLiteral("row_big")).backup,
             QStringLiteral("pending_too_large"));
    QCOMPARE(h.transport.puts.size(), 0);
}

void TstDriveBackup::aSecondDrainSkipsWhatAlreadyUploaded()
{
    Harness h;
    QVERIFY(h.backup.connectTarget(QStringLiteral("scope_d"),
                                   QStringLiteral("google_drive"),
                                   QStringLiteral("acct_d"),
                                   QStringLiteral("folder_d"),
                                   QLatin1String(kRawToken)));
    QVERIFY(h.seed(QStringLiteral("photo"), QStringLiteral("row_p"),
                   QStringLiteral("scope_d"), 40));
    h.backup.drain(QStringLiteral("scope_d"));
    QCOMPARE(h.transport.puts.size(), 1);
    h.backup.drain(QStringLiteral("scope_d"));
    QCOMPARE(h.transport.puts.size(), 1);
}

void TstDriveBackup::drainWithoutAWireLeavesTheRowPending()
{
    Harness h;
    QVERIFY(h.backup.connectTarget(QStringLiteral("scope_d"),
                                   QStringLiteral("google_drive"),
                                   QStringLiteral("acct_d"),
                                   QStringLiteral("folder_d"),
                                   QLatin1String(kRawToken)));
    QVERIFY(h.seed(QStringLiteral("photo"), QStringLiteral("row_p"),
                   QStringLiteral("scope_d"), 40));
    h.backup.setTransport(nullptr);
    const QVector<CaptureRecord> out = h.backup.drain(QStringLiteral("scope_d"));
    QCOMPARE(out.size(), 1);
    QCOMPARE(out.at(0).backup, QStringLiteral("pending"));
}

void TstDriveBackup::aRefusedSaveMarksTheReturnedRowsFailed()
{
    Harness h;
    QVERIFY(h.backup.connectTarget(QStringLiteral("scope_d"),
                                   QStringLiteral("google_drive"),
                                   QStringLiteral("acct_d"),
                                   QStringLiteral("folder_d"),
                                   QLatin1String(kRawToken)));
    QVERIFY(h.seed(QStringLiteral("photo"), QStringLiteral("row_p"),
                   QStringLiteral("scope_d"), 40));
    h.index.failNextSave = true;
    const QVector<CaptureRecord> out = h.backup.drain(QStringLiteral("scope_d"));
    QCOMPARE(out.size(), 1);
    QCOMPARE(out.at(0).backup, QStringLiteral("failed"));
}

void TstDriveBackup::declinedRowDoesNotDropTheNonDeclinedTarget()
{
    Harness h;
    // A declined scope and a connected scope written side by side. The load
    // must keep the non-declined one in targets, not lose it to the decline.
    QJsonObject doc;
    QJsonObject declined;
    declined.insert(QStringLiteral("declined"), true);
    doc.insert(QStringLiteral("scope_declined"), declined);
    QJsonObject connected;
    connected.insert(QStringLiteral("provider"), QStringLiteral("google_drive"));
    connected.insert(QStringLiteral("account_id"), QStringLiteral("acct_kelby"));
    connected.insert(QStringLiteral("folder_id"), QStringLiteral("folder_kelby"));
    connected.insert(QStringLiteral("token_ref"), QStringLiteral("t_ref"));
    doc.insert(QStringLiteral("scope_kelby"), connected);
    QVERIFY(JsonFileStore::write(QDir(h.tmp.path()).filePath("targets.json"), doc));

    DriveBackupController reloaded(&h.index, h.tmp.path(), h.secrets);
    QVERIFY(reloaded.hasTarget(QStringLiteral("scope_kelby")));
    QVERIFY(reloaded.declined(QStringLiteral("scope_declined")));
    QCOMPARE(reloaded.targetFor(QStringLiteral("scope_kelby")).accountId,
             QStringLiteral("acct_kelby"));
}

void TstDriveBackup::emptyPassUploadsRowsOfTheResolvedScope()
{
    Harness h;
    QVERIFY(h.backup.connectTarget(QStringLiteral("scope_d"),
                                   QStringLiteral("google_drive"),
                                   QStringLiteral("acct_d"),
                                   QStringLiteral("folder_d"),
                                   QLatin1String(kRawToken)));
    QVERIFY(h.seed(QStringLiteral("photo"), QStringLiteral("row_device"),
                   QStringLiteral("scope_d"), 40));
    QVERIFY(h.seed(QStringLiteral("photo"), QStringLiteral("row_blank"),
                   QString(), 40));

    // An empty ask is the automatic pass. It resolves to the sole target.
    // Rows stamped with that scope go up. A blank scope id is not that target.
    h.backup.startPass(QString());

    QCOMPARE(h.index.get(QStringLiteral("row_device")).backup,
             QStringLiteral("uploaded"));
    QCOMPARE(h.index.get(QStringLiteral("row_blank")).backup,
             QStringLiteral("local_only"));
    QCOMPARE(h.transport.puts.size(), 1);
    QCOMPARE(h.transport.puts.at(0).rowId, QStringLiteral("row_device"));
    QCOMPARE(h.transport.puts.at(0).scopeId, QStringLiteral("scope_d"));
}


namespace {
class AsyncStubDriveTransport : public DriveTransport
{
public:
    qint64 nextAsyncQuota = 500;
    std::function<void(qint64)> pendingQuota;
    std::function<void(bool)> pendingUpload;

    bool putFile(const DriveBackupTarget &, const CaptureRecord &, const QByteArray &) override
    {
        return false;
    }
    qint64 freeBytes(const DriveBackupTarget &) override { return -1; }
    void queryFreeBytesAsync(const DriveBackupTarget &,
                             const std::function<void(qint64)> &done) override
    {
        pendingQuota = done;
    }
    void putFileLater(const DriveBackupTarget &, const CaptureRecord &, const QString &,
                      const std::function<void(bool)> &done) override
    {
        pendingUpload = done;
    }
};
} // namespace

void TstDriveBackup::asyncQuotaAndDeferredUploadNotifyBackupChanged()
{
    Harness h;
    AsyncStubDriveTransport asyncWire;
    h.backup.setTransport(&asyncWire);
    QVERIFY(h.backup.connectTarget(QStringLiteral("scope_async"),
                                   QStringLiteral("google_drive"),
                                   QStringLiteral("kelby@example.com"),
                                   QStringLiteral("fld_1"),
                                   QStringLiteral("tok_1")));
    QVERIFY(h.seed(QStringLiteral("photo"), QStringLiteral("cap_small"),
                   QStringLiteral("scope_async"), 120));

    QSignalSpy spy(&h.backup, &DriveBackupController::backupChanged);
    h.backup.refreshFree(QStringLiteral("scope_async"));
    QCOMPARE(h.backup.spaceReport(QStringLiteral("scope_async")).freeBytes, qint64(-1));
    QVERIFY(bool(asyncWire.pendingQuota));
    asyncWire.pendingQuota(500);
    QCOMPARE(h.backup.spaceReport(QStringLiteral("scope_async")).freeBytes, qint64(500));
    QVERIFY(h.backup.spaceReport(QStringLiteral("scope_async")).fits);
    QCOMPARE(spy.count(), 1);

    h.backup.startPass(QStringLiteral("scope_async"));
    const int afterStart = spy.count();
    QVERIFY(bool(asyncWire.pendingUpload));
    asyncWire.pendingUpload(true);
    QCOMPARE(h.index.get(QStringLiteral("cap_small")).backup, QStringLiteral("uploaded"));
    QCOMPARE(h.backup.spaceReport(QStringLiteral("scope_async")).neededBytes, qint64(0));
    QVERIFY(spy.count() > afterStart);
}

QTEST_MAIN(TstDriveBackup)
#include "tst_drive_backup.moc"
