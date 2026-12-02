#pragma once

#include <QString>

/// The artwork pipeline log. Callers hold one and write through it.
/// There is no process-wide log.
class IPipelineLog
{
public:
    virtual ~IPipelineLog() = default;
    virtual void write(const QString &step, const QString &detail = QString()) = 0;
};
