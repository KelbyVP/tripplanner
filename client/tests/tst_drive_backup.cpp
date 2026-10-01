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
#include <QDir>
#include <QFile>
#include <QIODevice>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QVector>

#include "capture/CaptureIndex.h"
#include "capture/DriveBackupController.h"
#include "fake/FakeCaptureIndex.h"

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
    FakeDriveTransport transport;
    DriveBackupController backup{&index};

    Harness()
    {
        index.root = QDir(tmp.path()).filePath(QStringLiteral("captures"));
        backup.setTransport(&transport);
    }

    bool seed(const QString &kind, const QString &id,
              const QString &scopeId, qint64 byteCount)
    {
        CaptureRecord row;
        row.id = id;
        row.kind = kind;
        row.source = QStringLiteral("app_capture");
        row.path = id + QStringLiteral(".dat");
        row.bytes = byteCount;
        row.mime = QStringLiteral("application/octet-stream");
        row.scopeKind = QStringLiteral("personal");
        row.scopeId = scopeId;
        row.backup = QStringLiteral("local_only");
        ClockObservation clock;
        return index.commitFile(row, QByteArray(byteCount, 'x'),
                                QByteArray(), QString(), clock);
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

QTEST_MAIN(TstDriveBackup)
#include "tst_drive_backup.moc"
