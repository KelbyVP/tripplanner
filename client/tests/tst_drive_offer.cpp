// The Drive backup offer (product-spec 14.6). The Memories screen offers two
// controls - Connect Google Drive, and Not now - over the plan the green step
// decided. Connect starts this scope's own Drive sign-in and a successful
// sign-in writes a google_drive target for that traveler only; a second
// traveler's id is never written. Not now stores the decline and the same two
// controls remain available. The space line informs and does not block a
// capture. Google Photos is not a choice. The sign-in is fake here: the real
// consent page is production territory, and the client tree refuses the
// network that would open one.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QPointer>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QVector>

#include "fake/FakeCaptureIndex.h"
#include "memories/MemoriesViewModel.h"
#include "store/FileKeyValueStore.h"

namespace {

const char kRawToken[] = "ya29.raw-oauth-secret";

/// Test double for the Drive wire, the same shape tst_drive_backup uses.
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

    bool putFile(const DriveBackupTarget &target,
                 const CaptureRecord &row,
                 const QByteArray &bytes) override
    {
        puts.append({target.scopeId, target.accountId, target.folderId,
                     row.id, bytes});
        return true;
    }

    qint64 freeBytes(const DriveBackupTarget &target) override
    {
        return freeQuota;
    }
};

/// The fake sign-in the tests wire. Completes in-process; a negative decision
/// is an empty token, which is no consent.
class FakeDriveSignIn : public DriveSignIn
{
public:
    QStringList started;
    QString accountId{QStringLiteral("acct_d")};
    QString folderId{QStringLiteral("folder_d")};
    QString token{QLatin1String(kRawToken)};
    bool succeed{true};

    void startSignIn(const QString &scopeId,
                     const std::function<void(const QString &accountId,
                                              const QString &folderId,
                                              const QString &token)> &completion) override
    {
        started.append(scopeId);
        if (succeed)
            completion(accountId, folderId, token);
        else
            completion(accountId, folderId, QString());
    }
};

struct Harness {
    QTemporaryDir tmp;
    FakeCaptureIndex index;
    FileKeyValueStore kv{QDir(tmp.path()).filePath(QStringLiteral("secrets.json"))};
    kvp::auth::KeyValueSecretStore secrets{kv};
    FakeDriveTransport transport;
    DriveBackupController backup{&index, tmp.path(), secrets};
    MemoriesViewModel vm{nullptr};
    FakeDriveSignIn signIn;

    Harness()
    {
        index.root = QDir(tmp.path()).filePath(QStringLiteral("captures"));
        backup.setTransport(&transport);
        vm.setDriveBackup(&backup);
        vm.setDriveSignIn(&signIn);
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
};

} // namespace

class TstDriveOffer : public QObject
{
    Q_OBJECT

private slots:
    void fakeSignInWritesGoogleDriveTargetForThatTravelerOnly();
    void noConsentStoresNothing();
    void notNowStoresTheDeclineAndTheControlsRemain();
    void connectingOwnAccountLiftsAnEarlierDecline();
    void spaceLineInformsAndNeverBlocksTheTakeVerbs();
    void spaceLinePaintsUnknownSpaceAsWhatItIs();
};

void TstDriveOffer::fakeSignInWritesGoogleDriveTargetForThatTravelerOnly()
{
    Harness h;
    QSignalSpy changed(&h.vm, &MemoriesViewModel::driveChanged);

    h.vm.setScope(QStringLiteral("scope_kelby"));
    h.vm.connectDrive();

    // The sign-in started for the scope the screen shows...
    QCOMPARE(h.signIn.started.size(), 1);
    QCOMPARE(h.signIn.started.at(0), QStringLiteral("scope_kelby"));
    // ...and the successful sign-in wrote that traveler's own google_drive
    // target and nothing else.
    QVERIFY(h.backup.hasTarget(QStringLiteral("scope_kelby")));
    const DriveBackupTarget target =
        h.backup.targetFor(QStringLiteral("scope_kelby"));
    QCOMPARE(target.provider, QStringLiteral("google_drive"));
    QCOMPARE(target.scopeId, QStringLiteral("scope_kelby"));
    QCOMPARE(target.accountId, QStringLiteral("acct_d"));
    QCOMPARE(target.folderId, QStringLiteral("folder_d"));
    QVERIFY(!target.tokenRef.isEmpty());
    QVERIFY(target.tokenRef != QLatin1String(kRawToken));
    QVERIFY(h.vm.driveConnected());

    // A second traveler's id must not be written: no target, no row scope,
    // no token_ref minted under their name.
    QVERIFY(!h.backup.hasTarget(QStringLiteral("scope_dawn")));
    const DriveBackupTarget stranger =
        h.backup.targetFor(QStringLiteral("scope_dawn"));
    QVERIFY(stranger.provider.isEmpty());
    QVERIFY(stranger.scopeId != QStringLiteral("scope_dawn"));
    QVERIFY(stranger.tokenRef.isEmpty()
            || stranger.tokenRef
                != QStringLiteral("tripplanner.drive.token.scope_dawn"));
    QCOMPARE(stranger.toJson().value(QStringLiteral("scope")).toString(),
             QString());

    QVERIFY(changed.count() >= 1);
}

void TstDriveOffer::noConsentStoresNothing()
{
    Harness h;
    h.signIn.succeed = false;
    h.vm.setScope(QStringLiteral("scope_d"));
    h.vm.connectDrive();

    QVERIFY(h.signIn.started.size() == 1);
    QVERIFY(!h.backup.hasTarget(QStringLiteral("scope_d")));
    QVERIFY(!h.vm.driveConnected());
}

void TstDriveOffer::notNowStoresTheDeclineAndTheControlsRemain()
{
    Harness h;
    h.vm.setScope(QStringLiteral("scope_d"));
    h.vm.connectDrive();
    QVERIFY(h.backup.hasTarget(QStringLiteral("scope_d")));

    h.vm.notNow();

    QVERIFY(h.backup.declined(QStringLiteral("scope_d")));
    QVERIFY(!h.backup.hasTarget(QStringLiteral("scope_d")));
    QVERIFY(!h.vm.driveConnected());

    // After a decline the same two controls remain available: the binds are
    // still the offer's words, and nothing on the ViewModel retired them.
    QCOMPARE(h.vm.connectDriveLabel(), QStringLiteral("Connect Google Drive"));
    QCOMPARE(h.vm.notNowLabel(), QStringLiteral("Not now"));
}

void TstDriveOffer::connectingOwnAccountLiftsAnEarlierDecline()
{
    Harness h;
    h.vm.setScope(QStringLiteral("scope_d"));
    h.vm.notNow();
    QVERIFY(h.backup.declined(QStringLiteral("scope_d")));

    // The owner connecting their own account is a fresh decision.
    h.vm.connectDrive();

    QVERIFY(h.backup.hasTarget(QStringLiteral("scope_d")));
    QVERIFY(!h.backup.declined(QStringLiteral("scope_d")));
    QCOMPARE(h.backup.targetFor(QStringLiteral("scope_d")).provider,
             QStringLiteral("google_drive"));
}

void TstDriveOffer::spaceLineInformsAndNeverBlocksTheTakeVerbs()
{
    Harness h;
    h.vm.setScope(QStringLiteral("scope_d"));
    h.vm.connectDrive();
    QVERIFY(h.backup.hasTarget(QStringLiteral("scope_d")));
    h.transport.freeQuota = 150;
    QVERIFY(h.seed(QStringLiteral("video"), QStringLiteral("row_big"),
                   QStringLiteral("scope_d"), 200));

    const DriveSpaceReport report =
        h.backup.spaceReport(QStringLiteral("scope_d"));
    QVERIFY(!report.fits);

    // The shortfall is a line a traveler reads, not a gate: the line paints,
    // and the pass still runs - the file that fits still goes up.
    QVERIFY(!h.vm.driveSpaceLine().isEmpty());
    QVERIFY(h.vm.driveSpaceLine().contains(QStringLiteral("to back up")));
    QVERIFY(h.vm.driveSpaceLine().contains(QStringLiteral("free")));
    QVERIFY(h.seed(QStringLiteral("photo"), QStringLiteral("row_small"),
                   QStringLiteral("scope_d"), 40));
    h.backup.drain(QStringLiteral("scope_d"));
    QCOMPARE(h.transport.puts.size(), 1);
    QCOMPARE(h.transport.puts.at(0).rowId, QStringLiteral("row_small"));

    // The take verbs answer to nobody on this screen: the offer's words are
    // unchanged by the shortfall, and no ViewModel state stands between a
    // traveler and the camera.
    QCOMPARE(h.vm.connectDriveLabel(), QStringLiteral("Connect Google Drive"));
    QCOMPARE(h.vm.notNowLabel(), QStringLiteral("Not now"));
    QVERIFY(h.vm.driveConnected());
}

void TstDriveOffer::spaceLinePaintsUnknownSpaceAsWhatItIs()
{
    Harness h;
    h.vm.setScope(QStringLiteral("scope_d"));
    h.vm.connectDrive();
    QVERIFY(h.seed(QStringLiteral("photo"), QStringLiteral("row_p"),
                   QStringLiteral("scope_d"), 40));
    h.transport.freeQuota = -1;

    // Unknown space decides nothing: the line names what is still to send and
    // claims no free side, and it gates nothing.
    QVERIFY(h.vm.driveSpaceLine().contains(QStringLiteral("to back up")));
    QVERIFY(!h.vm.driveSpaceLine().contains(QStringLiteral("free")));
}

QTEST_MAIN(TstDriveOffer)
#include "tst_drive_offer.moc"
