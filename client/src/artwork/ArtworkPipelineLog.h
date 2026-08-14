#pragma once

#include <QString>

/// Append-only artwork pipeline log. Tests pass a temp path.
class ArtworkPipelineLog
{
public:
    static ArtworkPipelineLog &instance();

    /// Production: Roaming/TripPlanner/TripPlanner/logs/artwork-pipeline.log
    static QString defaultPath();

    void setPath(const QString &path);
    QString path() const;

    /// One ASCII line: timestamp, step, optional detail. No-op when path is empty.
    void write(const QString &step, const QString &detail = QString());

private:
    QString m_path;
};
