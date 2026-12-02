#pragma once

#include <QDateTime>

/// The one clock. Production reads `systemClock()`. A test passes `FixedClock`
/// and the caller copies the instants, so the test object does not have to
/// outlive the call.
class IClock
{
public:
    virtual ~IClock() = default;
    virtual QDateTime utcNow() const = 0;
    virtual QDateTime wallNow() const = 0;
};

class SystemClock final : public IClock
{
public:
    QDateTime utcNow() const override { return QDateTime::currentDateTimeUtc(); }
    QDateTime wallNow() const override { return QDateTime::currentDateTime(); }
};

/// `wall` is stored as given, including an invalid value. A one-argument clock
/// uses the same instant for both, which is the UTC-only stamp.
class FixedClock final : public IClock
{
public:
    explicit FixedClock(const QDateTime &utc)
        : m_utc(utc)
        , m_wall(utc)
    {
    }

    FixedClock(const QDateTime &utc, const QDateTime &wall)
        : m_utc(utc)
        , m_wall(wall)
    {
    }

    QDateTime utcNow() const override { return m_utc; }
    QDateTime wallNow() const override { return m_wall; }

private:
    QDateTime m_utc;
    QDateTime m_wall;
};

inline IClock &systemClock()
{
    static SystemClock clock;
    return clock;
}
