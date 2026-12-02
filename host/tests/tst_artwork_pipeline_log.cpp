// Pipeline log: one ASCII line per artwork step. Temp path in tests.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QCoreApplication>
#include <QDate>
#include <QTime>
#include <QTimeZone>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTemporaryDir>

#include "ArtworkPipelineLog.h"

class TstArtworkPipelineLog : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void writesTimestampedSteps();
    void anInjectedClockStampsThatWallTime();
    void createsParentDirs();
    void emptyPathWritesNothing();
    void defaultPathIsRoamingTripPlannerLogs();
    void omitsPasswordText();
    void omitsBarePasswordWord();
    void writeFailsWhenParentCannotBeCreated();
    void writeFailsWhenPathIsADirectory();
};

void TstArtworkPipelineLog::init()
{
    ArtworkPipelineLog::instance().setPath(QString());
    ArtworkPipelineLog::instance().setClock(systemClock());
}

void TstArtworkPipelineLog::cleanup()
{
    ArtworkPipelineLog::instance().setPath(QString());
    ArtworkPipelineLog::instance().setClock(systemClock());
}

void TstArtworkPipelineLog::writesTimestampedSteps()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path = QDir(tmp.path()).filePath(QStringLiteral("artwork-pipeline.log"));
    ArtworkPipelineLog::instance().setPath(path);

    ArtworkPipelineLog::instance().write(QStringLiteral("ensure start"),
                                         QStringLiteral("days:canada/halifax"));
    ArtworkPipelineLog::instance().write(
        QStringLiteral("list GET"),
        QStringLiteral("status=200 items=1 live=1 inflight=0"));
    ArtworkPipelineLog::instance().write(QStringLiteral("skip-live"),
                                         QStringLiteral("days:canada/halifax"));
    ArtworkPipelineLog::instance().write(QStringLiteral("POST requested"),
                                         QStringLiteral("days:canada/sydney-ns"));
    ArtworkPipelineLog::instance().write(QStringLiteral("poll tick"),
                                         QStringLiteral("days:canada/sydney-ns"));
    ArtworkPipelineLog::instance().write(QStringLiteral("token"), QStringLiteral("ok"));
    ArtworkPipelineLog::instance().write(QStringLiteral("download"),
                                         QStringLiteral("status=200 bytes=2048"));
    ArtworkPipelineLog::instance().write(
        QStringLiteral("cache write"),
        QStringLiteral("C:/Users/kelby/AppData/Roaming/TripPlanner/TripPlanner/artwork/x.png"));
    ArtworkPipelineLog::instance().write(
        QStringLiteral("ready"),
        QStringLiteral("days:canada/halifax file:///C:/tmp/canada-halifax.png"));
    ArtworkPipelineLog::instance().write(QStringLiteral("fail"),
                                         QStringLiteral("download failed"));
    ArtworkPipelineLog::instance().write(
        QStringLiteral("today-hero"),
        QStringLiteral("ready file:///C:/tmp/canada-halifax.png"));

    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray raw = f.readAll();
    f.close();
    QVERIFY(!raw.contains("password"));
    const QString text = QString::fromLatin1(raw);
    const QStringList lines = text.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    QCOMPARE(lines.size(), 11);
    QVERIFY(lines.first().contains(
        QRegularExpression(QStringLiteral("^\\d{4}-\\d{2}-\\d{2}T\\d{2}:\\d{2}:\\d{2} "))));
    QVERIFY(text.contains(QStringLiteral("ensure start days:canada/halifax")));
    QVERIFY(text.contains(QStringLiteral("list GET status=200 items=1 live=1 inflight=0")));
    QVERIFY(text.contains(QStringLiteral("skip-live days:canada/halifax")));
    QVERIFY(text.contains(QStringLiteral("POST requested days:canada/sydney-ns")));
    QVERIFY(text.contains(QStringLiteral("poll tick days:canada/sydney-ns")));
    QVERIFY(text.contains(QStringLiteral("token ok")));
    QVERIFY(text.contains(QStringLiteral("download status=200 bytes=2048")));
    QVERIFY(text.contains(QStringLiteral("cache write ")));
    QVERIFY(text.contains(QStringLiteral("ready days:canada/halifax file:///")));
    QVERIFY(text.contains(QStringLiteral("fail download failed")));
    QVERIFY(text.contains(QStringLiteral("today-hero ready file:///")));
}

void TstArtworkPipelineLog::anInjectedClockStampsThatWallTime()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path = QDir(tmp.path()).filePath(QStringLiteral("artwork-pipeline.log"));
    const QDateTime wall(QDate(2026, 9, 28), QTime(11, 5, 7), QTimeZone::UTC);
    FixedClock clock(wall);
    ArtworkPipelineLog::instance().setPath(path);
    ArtworkPipelineLog::instance().setClock(clock);
    ArtworkPipelineLog::instance().write(QStringLiteral("ensure start"),
                                         QStringLiteral("days:canada/halifax"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QString text = QString::fromLatin1(file.readAll());
    QVERIFY(text.startsWith(QStringLiteral("2026-09-28T11:05:07 ")));
}

void TstArtworkPipelineLog::createsParentDirs()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path =
        QDir(tmp.path()).filePath(QStringLiteral("logs/artwork-pipeline.log"));
    QVERIFY(!QFileInfo::exists(QFileInfo(path).absolutePath()));
    ArtworkPipelineLog::instance().setPath(path);
    ArtworkPipelineLog::instance().write(QStringLiteral("ensure start"),
                                         QStringLiteral("days:canada/halifax"));
    QVERIFY(QFile::exists(path));
}

void TstArtworkPipelineLog::emptyPathWritesNothing()
{
    ArtworkPipelineLog::instance().setPath(QString());
    ArtworkPipelineLog::instance().write(QStringLiteral("ensure start"),
                                         QStringLiteral("days:canada/halifax"));
    QVERIFY(ArtworkPipelineLog::instance().path().isEmpty());
}

void TstArtworkPipelineLog::defaultPathIsRoamingTripPlannerLogs()
{
    QCoreApplication::setOrganizationName(QStringLiteral("TripPlanner"));
    QCoreApplication::setApplicationName(QStringLiteral("TripPlanner"));
    const QString path = ArtworkPipelineLog::defaultPath();
    const QString norm = QDir::fromNativeSeparators(path);
    QVERIFY(norm.contains(
        QStringLiteral("AppData/Roaming/TripPlanner/TripPlanner/logs/artwork-pipeline.log")));
    QVERIFY(!norm.contains(QStringLiteral("projects/tripplanner")));
}

void TstArtworkPipelineLog::omitsPasswordText()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path = QDir(tmp.path()).filePath(QStringLiteral("artwork-pipeline.log"));
    ArtworkPipelineLog::instance().setPath(path);
    ArtworkPipelineLog::instance().write(
        QStringLiteral("token"),
        QStringLiteral("ok password=ArtClient-TripPlanner-01!"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray raw = f.readAll();
    QVERIFY(!raw.contains("ArtClient-TripPlanner-01!"));
    QVERIFY(!raw.contains("password="));
    QVERIFY(raw.contains("token"));
}

void TstArtworkPipelineLog::omitsBarePasswordWord()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path = QDir(tmp.path()).filePath(QStringLiteral("artwork-pipeline.log"));
    ArtworkPipelineLog::instance().setPath(path);
    ArtworkPipelineLog::instance().write(QStringLiteral("token"),
                                         QStringLiteral("leaked Password in detail"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray raw = f.readAll();
    QVERIFY(!raw.contains("Password"));
    QVERIFY(!raw.contains("leaked"));
    QVERIFY(raw.contains("token"));
}

void TstArtworkPipelineLog::writeFailsWhenParentCannotBeCreated()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString blocker = QDir(tmp.path()).filePath(QStringLiteral("blocker"));
    QFile f(blocker);
    QVERIFY(f.open(QIODevice::WriteOnly));
    QVERIFY(f.write(QByteArrayLiteral("x")) == 1);
    f.close();
    const QString path = QDir(blocker).filePath(QStringLiteral("logs/artwork-pipeline.log"));
    ArtworkPipelineLog::instance().setPath(path);
    ArtworkPipelineLog::instance().write(QStringLiteral("ensure start"),
                                         QStringLiteral("days:canada/halifax"));
    QVERIFY(!QFile::exists(path));
}

void TstArtworkPipelineLog::writeFailsWhenPathIsADirectory()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path = QDir(tmp.path()).filePath(QStringLiteral("artwork-pipeline.log"));
    QVERIFY(QDir().mkpath(path));
    ArtworkPipelineLog::instance().setPath(path);
    ArtworkPipelineLog::instance().write(QStringLiteral("ensure start"),
                                         QStringLiteral("days:canada/halifax"));
    QVERIFY(QFileInfo(path).isDir());
}

QTEST_MAIN(TstArtworkPipelineLog)
#include "tst_artwork_pipeline_log.moc"
