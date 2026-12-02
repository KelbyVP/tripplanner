#pragma once

#include "IClock.h"
#include "IPipelineLog.h"

#include <QString>

/// Append-only artwork pipeline log. The owner passes it in. Tests pass a temp path.
class ArtworkPipelineLog : public IPipelineLog
{
public:
    /// Production: Roaming/TripPlanner/TripPlanner/logs/artwork-pipeline.log
    static QString defaultPath();

    void setPath(const QString &path);
    QString path() const;
    void setClock(IClock &clock);

    /// One ASCII line: timestamp, step, optional detail. No-op when path is empty.
    void write(const QString &step, const QString &detail = QString()) override;

private:
    QString m_path;
    IClock *m_clock{&systemClock()};
};
