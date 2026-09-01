#pragma once

#include "ITripRepository.h"

#include <utility>

/// In-memory ITripRepository. Tests compile against this instead of FixtureTrip.
class FakeTripRepository : public ITripRepository
{
public:
    TripRepositorySignals &notifier() override { return m_notifier; }

    const TripSnapshot &snapshot() const override { return m_snapshot; }

    const DayRow *visibleDay() const override
    {
        return m_hasDay ? &m_day : nullptr;
    }

    QVector<DayRow> days() const override
    {
        if (m_rowsOverride)
            return m_dayRows;
        QVector<DayRow> rows;
        rows.reserve(m_snapshot.days.size());
        for (const TripData &day : m_snapshot.days)
            rows.append(dayRowFrom(day));
        return rows;
    }

    QVector<Occasion> occasions() const override
    {
        if (m_occasionsOverride)
            return m_occasionRows;
        return m_snapshot.visible.occasions;
    }

    /// Brief 11. A test drives the diary's resolved answer directly: the rows,
    /// the chip state, and the tag. Nothing here opens a file or a socket.
    QString occasionState() const override { return m_occasionState; }
    QString occasionSource() const override
    {
        if (!m_occasionSource.isEmpty())
            return m_occasionSource;
        return occasions().isEmpty() ? QStringLiteral("none")
                                     : QStringLiteral("fixture");
    }

    void setOccasionRows(QVector<Occasion> rows)
    {
        m_occasionRows = std::move(rows);
        m_occasionsOverride = true;
    }

    void setOccasionState(const QString &state) { m_occasionState = state; }
    void setOccasionSource(const QString &source) { m_occasionSource = source; }

    bool selectDate(QDate date) override
    {
        if (!date.isValid())
            return false;
        for (int i = 0; i < m_snapshot.days.size(); ++i) {
            if (m_snapshot.days.at(i).date != date)
                continue;
            if (i == m_selected)
                return true;
            m_selected = i;
            project();
            emit m_notifier.changed();
            return true;
        }
        return false;
    }

    bool selectPrevDay() override
    {
        if (!m_snapshot.canGoPrev)
            return false;
        --m_selected;
        project();
        emit m_notifier.changed();
        return true;
    }

    bool selectNextDay() override
    {
        if (!m_snapshot.canGoNext)
            return false;
        ++m_selected;
        project();
        emit m_notifier.changed();
        return true;
    }

    bool selectLiveDay() override
    {
        const int live = indexOfLiveDate();
        if (live == m_selected)
            return false;
        m_selected = live;
        project();
        emit m_notifier.changed();
        return true;
    }

    void refresh() override
    {
        ++refreshCalls;
        if (!holdRefresh)
            emit m_notifier.changed();
    }

    Source source() const override { return m_source; }
    SyncState state() const override { return m_state; }
    QDateTime asOf() const override { return m_asOf; }

    RepoError lastError() const override
    {
        if (m_state != SyncState::Failed)
            return {};
        if (m_error.code.isEmpty())
            return {QStringLiteral("failed"), {}, {}};
        return m_error;
    }

    bool isChecklistMember() const override { return m_checklistMember; }
    bool canEditChecklist() const override { return m_checklistEditor; }

    QJsonArray packingPlans() const override { return m_packPlans; }
    QJsonObject packingItemStates() const override { return m_packItemStates; }
    QString packState() const override { return m_packState; }
    QString packingTravelerId() const override { return m_packTravelerId; }
    QString packingWriteMessage() const override { return m_packWriteMessage; }
    void setPackingTravelerId(const QString &travelerId) override
    {
        m_packTravelerId = travelerId;
        ++setPackTravelerCalls;
        emit m_notifier.changed();
    }
    void setPacked(const QString &itemId, bool packed) override
    {
        lastPackedId = itemId;
        lastPacked = packed;
        ++setPackedCalls;
        m_packItemStates.insert(itemId, packed ? QStringLiteral("packed")
                                               : QStringLiteral("owned"));
        emit m_notifier.changed();
    }
    void refreshPack() override
    {
        ++refreshPackCalls;
        if (!holdRefresh)
            emit m_notifier.changed();
    }

    QString enqueue(const FieldWrite &write) override
    {
        lastWrite = write;
        ++enqueueCalls;
        return {};
    }

    QVector<WriteReceipt> pending() const override { return {}; }

    /// Brief 14. The group seam, driven directly: a test says what the feed
    /// holds and what a tap comes back as, and nothing here opens a socket.
    std::optional<GroupFeed> groupFeed() const override { return m_groupFeed; }

    void shareCheckin(const QString &status, std::optional<int> slackMinutes) override
    {
        lastShareStatus = status;
        lastShareSlack = slackMinutes;
        ++shareCalls;
        m_shareOutcome = m_nextShareOutcome;
    }

    QString shareOutcome() const override { return m_shareOutcome; }

    void setGroupFeed(const GroupFeed &feed) { m_groupFeed = feed; }
    void clearGroupFeed() { m_groupFeed.reset(); }
    /// What the next tap returns immediately.
    void setNextShareOutcome(const QString &outcome) { m_nextShareOutcome = outcome; }
    /// What the tap settles to a tick later, announced the way the live
    /// repository announces it: on the one changed signal.
    void settleShare(const QString &outcome)
    {
        m_shareOutcome = outcome;
        emit m_notifier.changed();
    }

    QString lastShareStatus;
    std::optional<int> lastShareSlack;
    int shareCalls{0};

    void setVisible(const TripData &data)
    {
        m_snapshot.visible = data;
        if (m_snapshot.days.isEmpty()) {
            m_snapshot.days = {data};
            m_selected = 0;
        }
        if (!m_rowOverride) {
            m_day = dayRowFrom(data);
            m_hasDay = data.date.isValid() || !data.portTitle.isEmpty()
                || !data.label.isEmpty();
        }
        m_snapshot.canGoPrev = m_selected > 0;
        m_snapshot.canGoNext = m_selected + 1 < m_snapshot.days.size();
        m_snapshot.isLiveDay = data.liveDate.isValid()
            && data.date == data.liveDate;
    }

    /// Brief 10 PR 5. The domain answer for the visible day, set apart from the
    /// display TripData. A repository may serve a live row while TripData is
    /// still parked on a fixture day, and the ViewModel must key off this one.
    void setVisibleRow(const DayRow &row)
    {
        m_day = row;
        m_hasDay = true;
        m_rowOverride = true;
    }

    /// The active calendar as domain rows, independent of snapshot().days.
    void setDayRows(QVector<DayRow> rows)
    {
        m_dayRows = std::move(rows);
        m_rowsOverride = true;
    }

    void setDays(QVector<TripData> days)
    {
        m_snapshot.days = std::move(days);
        m_selected = indexOfLiveDate();
        project();
    }

    void setArtwork(QHash<QString, ArtworkEntry> artwork)
    {
        m_snapshot.artwork = std::move(artwork);
    }

    void setCaptions(QHash<QString, CaptionEntry> captions)
    {
        m_snapshot.captions = std::move(captions);
    }

    void setSource(Source source)
    {
        m_source = source;
        // Never return fixture rows while reporting Live.
        if (m_source == Source::Live) {
            m_snapshot = {};
            m_day = {};
            m_hasDay = false;
            m_selected = 0;
        }
    }

    void setState(SyncState state) { m_state = state; }
    void setAsOf(const QDateTime &asOf) { m_asOf = asOf; }
    void setLastError(const RepoError &error) { m_error = error; }
    void setChecklistMember(bool member) { m_checklistMember = member; }
    void setChecklistEditor(bool editor) { m_checklistEditor = editor; }
    void setPackingPlans(const QJsonArray &plans) { m_packPlans = plans; }
    void setPackingItemStates(const QJsonObject &states) { m_packItemStates = states; }
    void setPackState(const QString &state) { m_packState = state; }
    void setPackWriteMessage(const QString &message) { m_packWriteMessage = message; }

    FieldWrite lastWrite;
    int enqueueCalls{0};
    int refreshCalls{0};
    int refreshPackCalls{0};
    int setPackedCalls{0};
    int setPackTravelerCalls{0};
    QString lastPackedId;
    bool lastPacked{false};
    bool holdRefresh{false};

    void emitChanged() { emit m_notifier.changed(); }
    void emitWriteSettled(const QString &writeId)
    {
        emit m_notifier.writeSettled(writeId);
    }
    void emitWriteConflicted(const QString &writeId, const QString &collection,
                             const QString &uuid, const QString &field)
    {
        emit m_notifier.writeConflicted(writeId, collection, uuid, field);
    }

private:
    int indexOfLiveDate() const
    {
        const QDate live = m_snapshot.visible.liveDate;
        if (live.isValid()) {
            for (int i = 0; i < m_snapshot.days.size(); ++i) {
                if (m_snapshot.days.at(i).date == live)
                    return i;
            }
        }
        return 0;
    }

    void project()
    {
        if (m_snapshot.days.isEmpty()) {
            m_selected = 0;
            m_hasDay = m_snapshot.visible.date.isValid()
                || !m_snapshot.visible.portTitle.isEmpty()
                || !m_snapshot.visible.label.isEmpty();
            if (m_hasDay && !m_rowOverride)
                m_day = dayRowFrom(m_snapshot.visible);
            m_snapshot.canGoPrev = false;
            m_snapshot.canGoNext = false;
            m_snapshot.isLiveDay = false;
            return;
        }
        if (m_selected < 0)
            m_selected = 0;
        if (m_selected >= m_snapshot.days.size())
            m_selected = m_snapshot.days.size() - 1;
        const TripData header = m_snapshot.visible;
        m_snapshot.visible = m_snapshot.days.at(m_selected);
        if (!header.label.isEmpty())
            m_snapshot.visible.label = header.label;
        if (!header.shipShortName.isEmpty())
            m_snapshot.visible.shipShortName = header.shipShortName;
        if (header.dayCount > 0)
            m_snapshot.visible.dayCount = header.dayCount;
        if (header.liveDate.isValid())
            m_snapshot.visible.liveDate = header.liveDate;
        if (!m_rowOverride)
            m_day = dayRowFrom(m_snapshot.visible);
        m_hasDay = true;
        m_snapshot.canGoPrev = m_selected > 0;
        m_snapshot.canGoNext = m_selected + 1 < m_snapshot.days.size();
        m_snapshot.isLiveDay = m_snapshot.visible.liveDate.isValid()
            && m_snapshot.visible.date == m_snapshot.visible.liveDate;
    }

    TripRepositorySignals m_notifier;
    TripSnapshot m_snapshot;
    QVector<DayRow> m_dayRows;
    DayRow m_day;
    bool m_rowOverride{false};
    bool m_rowsOverride{false};
    bool m_hasDay{false};
    int m_selected{0};
    Source m_source{Source::Fixture};
    SyncState m_state{SyncState::Idle};
    QDateTime m_asOf;
    RepoError m_error;
    bool m_checklistMember{false};
    bool m_checklistEditor{false};
    QVector<Occasion> m_occasionRows;
    bool m_occasionsOverride{false};
    QString m_occasionState{QStringLiteral("idle")};
    QString m_occasionSource;
    std::optional<GroupFeed> m_groupFeed;
    QString m_shareOutcome;
    QString m_nextShareOutcome{QStringLiteral("off")};
    QJsonArray m_packPlans;
    QJsonObject m_packItemStates;
    QString m_packState{QStringLiteral("idle")};
    QString m_packTravelerId;
    QString m_packWriteMessage;
};
