#include "ArtworkPipelineLog.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>

ArtworkPipelineLog &ArtworkPipelineLog::instance()
{
    static ArtworkPipelineLog log;
    return log;
}

QString ArtworkPipelineLog::defaultPath()
{
    // AppDataLocation is Roaming/TripPlanner/TripPlanner after main() sets org+app.
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .filePath(QStringLiteral("logs/artwork-pipeline.log"));
}

void ArtworkPipelineLog::setPath(const QString &path)
{
    m_path = path;
}

QString ArtworkPipelineLog::path() const
{
    return m_path;
}

void ArtworkPipelineLog::setClock(IClock &clock)
{
    m_clock = &clock;
}

void ArtworkPipelineLog::write(const QString &step, const QString &detail)
{
    if (m_path.isEmpty() || step.isEmpty())
        return;

    QString safeDetail = detail;
    static const QRegularExpression secret(
        QStringLiteral("\\s*password=\\S+"),
        QRegularExpression::CaseInsensitiveOption);
    safeDetail.remove(secret);
    if (safeDetail.contains(QStringLiteral("password"), Qt::CaseInsensitive))
        safeDetail.clear();

    const QFileInfo info(m_path);
    if (!QDir().mkpath(info.absolutePath()))
        return;
    QFile f(m_path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Append))
        return;

    const QString ts =
        m_clock->wallNow().toString(QStringLiteral("yyyy-MM-ddTHH:mm:ss"));
    QString line = ts + QLatin1Char(' ') + step;
    if (!safeDetail.isEmpty())
        line += QLatin1Char(' ') + safeDetail;
    line += QLatin1Char('\n');
    f.write(line.toLatin1());
}
