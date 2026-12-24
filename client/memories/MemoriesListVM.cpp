#include "memories/MemoriesListVM.h"
#include "memories/MemoriesViewModel.h"
#include "memories/MemoriesFormat.h"
#include "capture/LocationSource.h"
#include "capture/CaptureController.h"
#include <QLocale>
#include <algorithm>
#include <optional>

void MemoriesListVM::setIndex(CaptureIndex *index)
{
    if (m_owner.m_index == index)
        return;
    m_owner.m_index = index;
    rebuild();
}

QAbstractItemModel *MemoriesListVM::items() const
{
    return const_cast<MemoryListModel *>(&m_owner.m_items);
}

QAbstractItemModel *MemoriesListVM::trashItems() const
{
    return const_cast<MemoryListModel *>(&m_owner.m_trash);
}

bool MemoriesListVM::hasItems() const
{
    return count() > 0;
}

int MemoriesListVM::count() const
{
    int n = 0;
    for (const MemoryRowView &row : m_owner.m_items.rows()) {
        if (!row.isHeader)
            ++n;
    }
    return n;
}

int MemoriesListVM::trashCount() const
{
    int n = 0;
    for (const MemoryRowView &row : m_owner.m_trash.rows()) {
        if (!row.isHeader)
            ++n;
    }
    return n;
}

QString MemoriesListVM::emptyLine() const
{
    return m_owner.m_capturedCount == 0 ? memoriesWordCountEmpty() : QString();
}

QString MemoriesListVM::filterEmptyLine() const
{
    if (m_owner.m_capturedCount > 0 && count() == 0)
        return QStringLiteral("Nothing in this view.");
    return {};
}

QString MemoriesListVM::trashLabel() const
{
    return trashCount() > 0 ? QStringLiteral("Trash") : QString();
}

void MemoriesListVM::setKindFilter(const QString &kind)
{
    const QString next = kind.trimmed();
    if (next == m_owner.m_kindFilter)
        return;
    if (!next.isEmpty() && next != QLatin1String("photo") && next != QLatin1String("video")
        && next != QLatin1String("voice") && next != QLatin1String("note")) {
        return;
    }
    m_owner.m_kindFilter = next;
    emit m_owner.kindFilterChanged();
    rebuild();
}

void MemoriesListVM::refresh()
{
    if (m_owner.m_index) {
        m_owner.m_index->repairSidewaysLandscapes();
        if (m_owner.m_location) {
            const std::optional<CaptureCoords> fix = m_owner.m_location->coords();
            if (fix.has_value())
                m_owner.m_index->fillEmptyPlaces(fix->lat, fix->lon, m_owner.m_location->placeName());
        }
        m_owner.m_index->purgeExpired();
    }
    if (m_owner.m_capture)
        m_owner.m_review.setOffers(m_owner.m_capture->rankedOffers());
    rebuild();
}

QString MemoriesListVM::dayHeading(const QString &isoDay) const
{
    const QDate day = QDate::fromString(isoDay, Qt::ISODate);
    if (!day.isValid())
        return isoDay;
    return QLocale(QLocale::English, QLocale::UnitedStates).toString(day, QStringLiteral("dddd, MMMM d"));
}

void MemoriesListVM::openDay(const QString &dayDate)
{
    if (dayDate.isEmpty())
        return;
    for (const MemoryRowView &row : m_owner.m_items.rows()) {
        if (row.isHeader || row.id.isEmpty() || row.dayDate != dayDate)
            continue;
        m_owner.m_detail.select(row.id);
        return;
    }
}

void MemoriesListVM::rebuild()
{
    QVector<CaptureRecord> visible;
    QVector<CaptureRecord> trash;
    if (m_owner.m_index) {
        visible = m_owner.m_index->listVisible();
        trash = m_owner.m_index->listTrash();
    }
    std::sort(visible.begin(), visible.end(), [](const CaptureRecord &a, const CaptureRecord &b) {
        if (a.dayDate != b.dayDate)
            return a.dayDate > b.dayDate;
        if (a.shipAt != b.shipAt)
            return a.shipAt > b.shipAt;
        return a.id > b.id;
    });
    m_owner.m_capturedCount = visible.size();
    QVector<MemoryRowView> painted;
    QString lastDay;
    for (const CaptureRecord &rec : visible) {
        if (!m_owner.m_kindFilter.isEmpty() && rec.kind != m_owner.m_kindFilter)
            continue;
        if (!rec.dayDate.isEmpty() && rec.dayDate != lastDay) {
            MemoryRowView header;
            header.isHeader = true;
            header.dayDate = rec.dayDate;
            painted.append(header);
            lastDay = rec.dayDate;
        }
        MemoryRowView row;
        row.id = rec.id;
        row.kind = rec.kind;
        row.source = rec.source;
        row.poster = m_owner.m_copy.posterUrlOf(rec);
        row.fileUrl = m_owner.m_copy.fileUrlOf(rec);
        row.transcript = rec.transcript;
        if (rec.kind == QLatin1String("photo"))
            row.poster = m_owner.m_copy.fileUrlOf(rec);
        row.caption = rec.caption;
        row.dayDate = rec.dayDate;
        row.shipTime = rec.shipAt;
        row.kindLabel = m_owner.m_copy.kindLabelOf(rec.kind);
        row.durationLine = m_owner.m_copy.durationLineOf(rec.durationMs, rec.kind);
        row.whenLine = memoriesWhenStamp(rec.wallAt.isEmpty() ? rec.shipAt : rec.wallAt,
                                 QStringLiteral("h:mm AP"));
        row.placeLine = m_owner.m_detail.whereLine(rec);
        if (row.caption.isEmpty())
            row.caption = row.kindLabel;
        painted.append(row);
    }
    m_owner.m_items.setRows(painted);

    QVector<MemoryRowView> trashRows;
    for (const CaptureRecord &rec : trash) {
        MemoryRowView row;
        row.id = rec.id;
        row.kind = rec.kind;
        row.isTrash = true;
        row.kindLabel = m_owner.m_copy.kindLabelOf(rec.kind);
        row.caption = rec.caption;
        if (row.caption.isEmpty())
            row.caption = row.kindLabel;
        row.dayDate = rec.dayDate;
        row.trashLeaveLine = m_owner.m_copy.leaveLineOf(rec.trashAfter);
        trashRows.append(row);
    }
    m_owner.m_trash.setRows(trashRows);
    emit m_owner.itemsChanged();
    emit m_owner.trashChanged();
    // A capture that lands changes what is still to send, so the space line
    // re-answers with the rows the index now holds.
    emit m_owner.driveChanged();
    m_owner.m_people.rebuildCandidates();
    m_owner.m_studio.syncAll();
    if (trashCount() == 0 && m_owner.m_trashOpen) {
        m_owner.m_trashOpen = false;
        emit m_owner.trashOpenChanged();
    }
}
