#pragma once

#include "core/IFieldWriteQueue.h"
#include "core/IGroupFeed.h"

/// The design fixture's write answer: nothing is queued.
class NullFieldWriteQueue final : public IFieldWriteQueue
{
public:
    QString enqueue(const FieldWrite &) override { return {}; }
    QVector<WriteReceipt> pending() const override { return {}; }
};

/// The design fixture's group answer: there is no feed, and a tap says so.
class NullGroupFeed final : public IGroupFeed
{
public:
    std::optional<GroupFeed> groupFeed() const override { return std::nullopt; }
    void shareCheckin(const QString &, std::optional<int>) override
    {
        m_outcome = QStringLiteral("off");
    }
    QString shareOutcome() const override { return m_outcome; }

private:
    QString m_outcome;
};
