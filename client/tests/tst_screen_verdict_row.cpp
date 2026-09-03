// Brief 19 PR 1 K10. The verdict rides the Brief 15 index.json row and stays on
// the device: no key at all until an item is screened, a fail-closed read of a
// file this build cannot fully name, and dropped on ingest so a remote row can
// never carry one in.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include "capture/CaptureIndex.h"
#include "fake/FakePlatformServices.h"

namespace {

const QString kPhotoId = QStringLiteral("c0ffee00-0000-4000-8000-000000000001");

CaptureRecord samplePhoto()
{
    CaptureRecord row;
    row.id = kPhotoId;
    row.kind = QStringLiteral("photo");
    row.source = QStringLiteral("app_capture");
    row.path = QStringLiteral("2026-09-27/") + kPhotoId + QStringLiteral(".jpg");
    row.mime = QStringLiteral("image/jpeg");
    row.bytes = 12;
    row.sha256 = QString(64, QLatin1Char('a'));
    row.wallAt = QStringLiteral("2026-09-27T14:03:11-03:00");
    row.dayDate = QStringLiteral("2026-09-27");
    row.dayId = QStringLiteral("day_01");
    row.scopeKind = QStringLiteral("personal");
    row.reviewState = QStringLiteral("kept");
    row.backup = QStringLiteral("local_only");
    row.remoteId = QStringLiteral("remote-1");
    return row;
}

QString indexPath(const QString &root)
{
    return QDir(root).filePath(QStringLiteral("index.json"));
}

QByteArray readRaw(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

bool writeRaw(const QString &path, const QByteArray &bytes)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    const bool ok = file.write(bytes) == bytes.size();
    file.close();
    return ok;
}

QJsonObject firstEntry(const QString &root)
{
    return QJsonDocument::fromJson(readRaw(indexPath(root)))
        .object()
        .value(QStringLiteral("entries"))
        .toArray()
        .at(0)
        .toObject();
}

/// Replace entries[0].screen with whatever a future build, a truncation or a
/// hand edit might have left there.
bool plantScreen(const QString &root, const QJsonValue &screen)
{
    QJsonObject rootObj = QJsonDocument::fromJson(readRaw(indexPath(root))).object();
    QJsonArray entries = rootObj.value(QStringLiteral("entries")).toArray();
    QJsonObject entry = entries.at(0).toObject();
    if (screen.isUndefined())
        entry.remove(QStringLiteral("screen"));
    else
        entry.insert(QStringLiteral("screen"), screen);
    entries.replace(0, entry);
    rootObj.insert(QStringLiteral("entries"), entries);
    return writeRaw(indexPath(root), QJsonDocument(rootObj).toJson());
}

ScreenVerdict heldFor(const QVector<ScreenCategory> &fired)
{
    ScreenVerdict verdict;
    verdict.classified = true;
    verdict.categories = fired;
    screenApplyWorstWins(verdict);
    return verdict;
}

} // namespace

class TstScreenVerdictRow : public QObject
{
    Q_OBJECT

private slots:
    void unscreenedRowWritesNoScreenKey();
    void verdictRoundTripsThroughIndexJson();
    void proposedVerdictRoundTrips();
    void unknownOutcomeTokenLoadsHeldBack();
    void unknownCategoryTokenForcesHeldBack();
    void proposedWithACategoryLoadsHeldBack();
    void nonObjectScreenValueLeavesNoVerdict();
    void ingestRemoteDropsAnyVerdict();
};

// Absent is the normal state and it is not clean: a row nobody screened simply
// carries no verdict, and the Brief 15 key set is unchanged.
void TstScreenVerdictRow::unscreenedRowWritesNoScreenKey()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(samplePhoto()));

    QVERIFY(!firstEntry(tmp.path()).contains(QStringLiteral("screen")));

    FileCaptureIndex loaded(tmp.path(), platform);
    QVERIFY(!loaded.get(kPhotoId).screen.has_value());
}

void TstScreenVerdictRow::verdictRoundTripsThroughIndexJson()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);

    CaptureRecord row = samplePhoto();
    row.screen = heldFor({ScreenCategory::Screenshot, ScreenCategory::Document});
    QVERIFY(idx.append(row));

    const QJsonObject json = firstEntry(tmp.path());
    QVERIFY(json.value(QStringLiteral("screen")).isObject());
    const QJsonObject screen = json.value(QStringLiteral("screen")).toObject();
    QCOMPARE(screen.value(QStringLiteral("outcome")).toString(),
             QStringLiteral("held_back"));
    QCOMPARE(screen.value(QStringLiteral("classified")).toBool(), true);
    const QJsonArray cats = screen.value(QStringLiteral("categories")).toArray();
    QCOMPARE(cats.size(), 2);
    QCOMPARE(cats.at(0).toString(), QStringLiteral("document"));
    QCOMPARE(cats.at(1).toString(), QStringLiteral("screenshot"));

    FileCaptureIndex loaded(tmp.path(), platform);
    const CaptureRecord back = loaded.get(kPhotoId);
    QVERIFY(back.screen.has_value());
    QVERIFY(back.screen->outcome == ScreenOutcome::HeldBack);
    QVERIFY(back.screen->classified);
    QCOMPARE(back.screen->categories, row.screen->categories);
    QVERIFY(back.screen->reason.has_value());
    QVERIFY(*back.screen->reason == ScreenCategory::Document);
}

void TstScreenVerdictRow::proposedVerdictRoundTrips()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);

    CaptureRecord row = samplePhoto();
    ScreenVerdict clean;
    clean.classified = true;
    clean.outcome = ScreenOutcome::Proposed;
    row.screen = clean;
    QVERIFY(idx.append(row));

    QCOMPARE(firstEntry(tmp.path())
                 .value(QStringLiteral("screen"))
                 .toObject()
                 .value(QStringLiteral("outcome"))
                 .toString(),
             QStringLiteral("proposed"));

    FileCaptureIndex loaded(tmp.path(), platform);
    const CaptureRecord back = loaded.get(kPhotoId);
    QVERIFY(back.screen.has_value());
    QVERIFY(back.screen->outcome == ScreenOutcome::Proposed);
    QVERIFY(back.screen->classified);
    QVERIFY(back.screen->categories.isEmpty());
    QVERIFY(!back.screen->reason.has_value());
}

void TstScreenVerdictRow::unknownOutcomeTokenLoadsHeldBack()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(samplePhoto()));

    QJsonObject screen;
    screen.insert(QStringLiteral("outcome"), QStringLiteral("probably_fine"));
    screen.insert(QStringLiteral("classified"), true);
    screen.insert(QStringLiteral("categories"), QJsonArray());
    QVERIFY(plantScreen(tmp.path(), screen));

    FileCaptureIndex loaded(tmp.path(), platform);
    const CaptureRecord back = loaded.get(kPhotoId);
    QVERIFY(back.screen.has_value());
    QVERIFY(back.screen->outcome == ScreenOutcome::HeldBack);
}

// A category this build cannot name means a newer build wrote the file. It is
// not safe to read what is left as clean.
void TstScreenVerdictRow::unknownCategoryTokenForcesHeldBack()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(samplePhoto()));

    QJsonArray cats;
    cats.append(QStringLiteral("weapon"));
    QJsonObject screen;
    screen.insert(QStringLiteral("outcome"), QStringLiteral("proposed"));
    screen.insert(QStringLiteral("classified"), true);
    screen.insert(QStringLiteral("categories"), cats);
    QVERIFY(plantScreen(tmp.path(), screen));

    FileCaptureIndex loaded(tmp.path(), platform);
    const CaptureRecord back = loaded.get(kPhotoId);
    QVERIFY(back.screen.has_value());
    QVERIFY(back.screen->outcome == ScreenOutcome::HeldBack);
    QVERIFY(back.screen->categories.isEmpty());
    QVERIFY(!back.screen->reason.has_value());
}

void TstScreenVerdictRow::proposedWithACategoryLoadsHeldBack()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(samplePhoto()));

    QJsonArray cats;
    cats.append(QStringLiteral("screenshot"));
    cats.append(QStringLiteral("nudity"));
    QJsonObject screen;
    screen.insert(QStringLiteral("outcome"), QStringLiteral("proposed"));
    screen.insert(QStringLiteral("classified"), true);
    screen.insert(QStringLiteral("categories"), cats);
    QVERIFY(plantScreen(tmp.path(), screen));

    FileCaptureIndex loaded(tmp.path(), platform);
    const CaptureRecord back = loaded.get(kPhotoId);
    QVERIFY(back.screen.has_value());
    QVERIFY(back.screen->outcome == ScreenOutcome::HeldBack);
    // Worst wins on load too, so the file's order cannot change the reason.
    QVERIFY(back.screen->reason.has_value());
    QVERIFY(*back.screen->reason == ScreenCategory::Nudity);
    QCOMPARE(back.screen->categories.size(), 2);
    QVERIFY(back.screen->categories.first() == ScreenCategory::Nudity);
}

void TstScreenVerdictRow::nonObjectScreenValueLeavesNoVerdict()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(samplePhoto()));
    QVERIFY(plantScreen(tmp.path(), QJsonValue(QStringLiteral("held_back"))));

    FileCaptureIndex loaded(tmp.path(), platform);
    const CaptureRecord back = loaded.get(kPhotoId);
    QVERIFY(!back.screen.has_value());
    // No verdict is not a clean verdict.
    QVERIFY(!back.screened);
}

// K10. A label is a derived artifact of the device that made it. A row arriving
// from the server carries none, whatever it claims.
void TstScreenVerdictRow::ingestRemoteDropsAnyVerdict()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(samplePhoto()));

    CaptureRecord incoming = samplePhoto();
    ScreenVerdict claimed;
    claimed.classified = true;
    claimed.outcome = ScreenOutcome::Proposed;
    incoming.screen = claimed;
    QVERIFY(idx.ingestRemote(incoming, QByteArrayLiteral("x")));

    QVERIFY(!idx.get(kPhotoId).screen.has_value());
    QVERIFY(!firstEntry(tmp.path()).contains(QStringLiteral("screen")));
}

QTEST_MAIN(TstScreenVerdictRow)
#include "tst_screen_verdict_row.moc"
