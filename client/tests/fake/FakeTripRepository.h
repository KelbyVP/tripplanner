#pragma once

#include "FixtureTrip.h"
#include "ITripRepository.h"

#include <utility>

class FakeTripRepository : public ITripRepository
{
public:
    TripRepositorySignals *repoSignals() { return &m_repoSignals; }

    const TripSnapshot &snapshot() const override { return m_snapshot; }

    const DayRow *visibleDay() const override
    {
        if (m_snapshot.selectedIndex < 0
            || m_snapshot.selectedIndex >= m_snapshot.days.size())
            return nullptr;
        return &m_snapshot.days.at(m_snapshot.selectedIndex);
    }

    QVector<Occasion> occasions() const override
    {
        const DayRow *day = visibleDay();
        return day ? day->occasions : QVector<Occasion>{};
    }

    bool selectDate(QDate date) override
    {
        if (!date.isValid())
            return false;
        for (int i = 0; i < m_snapshot.days.size(); ++i) {
            if (m_snapshot.days.at(i).date != date)
                continue;
            if (i == m_snapshot.selectedIndex)
                return true;
            m_snapshot.selectedIndex = i;
            emit m_repoSignals.changed();
            return true;
        }
        return false;
    }

    bool selectPrevDay() override
    {
        if (m_snapshot.selectedIndex <= 0)
            return false;
        --m_snapshot.selectedIndex;
        emit m_repoSignals.changed();
        return true;
    }

    bool selectNextDay() override
    {
        if (m_snapshot.selectedIndex + 1 >= m_snapshot.days.size())
            return false;
        ++m_snapshot.selectedIndex;
        emit m_repoSignals.changed();
        return true;
    }

    bool selectLiveDay() override
    {
        int live = 0;
        if (m_snapshot.header.liveDate.isValid()) {
            for (int i = 0; i < m_snapshot.days.size(); ++i) {
                if (m_snapshot.days.at(i).date == m_snapshot.header.liveDate) {
                    live = i;
                    break;
                }
            }
        }
        if (live == m_snapshot.selectedIndex)
            return true;
        m_snapshot.selectedIndex = live;
        emit m_repoSignals.changed();
        return true;
    }

    void refresh() override { ++refreshCount; }

    Source source() const override { return m_snapshot.source; }
    SyncState state() const override { return m_snapshot.state; }
    QDateTime asOf() const override { return m_snapshot.asOf; }
    RepoError lastError() const override { return m_snapshot.lastError; }
    bool isChecklistMember() const override { return m_snapshot.isChecklistMember; }
    bool canEditChecklist() const override { return m_snapshot.canEditChecklist; }

    QString enqueue(const FieldWrite &write) override
    {
        enqueued.append(write);
        const QString writeId = QStringLiteral("w%1").arg(++m_nextId);
        m_pending.append({writeId, WriteState::Queued, {}});
        emit m_repoSignals.changed();
        return writeId;
    }

    QVector<WriteReceipt> pending() const override { return m_pending; }

    void setSnapshot(TripSnapshot snapshot)
    {
        m_snapshot = std::move(snapshot);
        emit m_repoSignals.changed();
    }

    void setVisibleDay(DayRow row)
    {
        m_snapshot.header.label = row.label;
        m_snapshot.header.shipShortName = row.shipShortName;
        m_snapshot.header.dayCount = row.dayCount;
        m_snapshot.header.liveDate = row.liveDate;
        m_snapshot.days = {std::move(row)};
        m_snapshot.selectedIndex = 0;
        m_snapshot.state = SyncState::Ready;
        emit m_repoSignals.changed();
    }

    void setSource(Source source)
    {
        m_snapshot.source = source;
        emit m_repoSignals.changed();
    }

    void setState(SyncState state)
    {
        m_snapshot.state = state;
        if (state == SyncState::Failed && m_snapshot.lastError.code.isEmpty())
            m_snapshot.lastError.code = QStringLiteral("failed");
        if (state != SyncState::Failed)
            m_snapshot.lastError = {};
        emit m_repoSignals.changed();
    }

    void setLastError(RepoError error)
    {
        m_snapshot.lastError = error;
        if (!error.code.isEmpty())
            m_snapshot.state = SyncState::Failed;
        else if (m_snapshot.state == SyncState::Failed)
            m_snapshot.state = SyncState::Idle;
        emit m_repoSignals.changed();
    }

    void setChecklist(bool member, bool edit)
    {
        m_snapshot.isChecklistMember = member;
        m_snapshot.canEditChecklist = edit;
        emit m_repoSignals.changed();
    }

    void loadFromTrip(const FixtureTrip &trip)
    {
        m_snapshot.source = Source::Fixture;
        m_snapshot.state = trip.days().isEmpty() ? SyncState::Idle : SyncState::Ready;
        m_snapshot.asOf = QDateTime();
        m_snapshot.lastError = {};
        const TripData &visible = trip.data();
        m_snapshot.header.label = visible.label;
        m_snapshot.header.shipShortName = visible.shipShortName;
        m_snapshot.header.dayCount = visible.dayCount;
        m_snapshot.header.liveDate = visible.liveDate;
        m_snapshot.days = trip.days();
        m_snapshot.selectedIndex = 0;
        for (int i = 0; i < m_snapshot.days.size(); ++i) {
            m_snapshot.days[i].label = m_snapshot.header.label;
            m_snapshot.days[i].shipShortName = m_snapshot.header.shipShortName;
            m_snapshot.days[i].dayCount = m_snapshot.header.dayCount;
            m_snapshot.days[i].liveDate = m_snapshot.header.liveDate;
        }
        for (int i = 0; i < m_snapshot.days.size(); ++i) {
            const DayRow &row = m_snapshot.days.at(i);
            if (row.date == visible.date && row.dayNumber == visible.dayNumber
                && row.portTitle == visible.portTitle) {
                m_snapshot.selectedIndex = i;
                break;
            }
        }
        m_snapshot.isChecklistMember = true;
        m_snapshot.canEditChecklist = true;
        m_snapshot.artworkByKey = trip.manifest();
        m_snapshot.captionByDate = trip.captionsManifest();
        emit m_repoSignals.changed();
    }

    QVector<FieldWrite> enqueued;
    int refreshCount{0};

private:
    TripSnapshot m_snapshot;
    QVector<WriteReceipt> m_pending;
    TripRepositorySignals m_repoSignals;
    int m_nextId{0};
};
