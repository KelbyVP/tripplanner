#include "memories/MemoryDetailVM.h"
#include "memories/MemoriesViewModel.h"
#include "memories/MemoriesFormat.h"
#include "capture/LocationSource.h"

bool MemoryDetailVM::selectNeighbor(int delta)
{
    if (delta == 0)
        return false;
    const int step = delta > 0 ? 1 : -1;
    QStringList ids;
    for (const MemoryRowView &row : m_owner.m_items.rows()) {
        if (!row.isHeader && !row.id.isEmpty())
            ids.append(row.id);
    }
    const int at = ids.indexOf(m_owner.m_selectedId);
    if (at < 0)
        return false;
    const int next = at + step;
    if (next < 0 || next >= ids.size())
        return false;
    select(ids.at(next));
    return true;
}

QString MemoryDetailVM::neighborSource(int delta) const
{
    if (delta == 0 || !m_owner.m_index)
        return {};
    const int step = delta > 0 ? 1 : -1;
    QStringList ids;
    for (const MemoryRowView &row : m_owner.m_items.rows()) {
        if (!row.isHeader && !row.id.isEmpty())
            ids.append(row.id);
    }
    const int at = ids.indexOf(m_owner.m_selectedId);
    if (at < 0)
        return {};
    const int next = at + step;
    if (next < 0 || next >= ids.size())
        return {};
    // A swipe preview is a photo, never the video file itself. A video's
    // neighbor is its poster, exactly as the still's source chooses the poster
    // for a video - so the incoming image never decodes a video container.
    const CaptureRecord neighbor = m_owner.m_index->get(ids.at(next));
    if (neighbor.kind == QLatin1String("video"))
        return m_owner.m_copy.posterUrlOf(neighbor);
    return m_owner.m_copy.fileUrlOf(neighbor);
}

void MemoryDetailVM::setLocation(LocationSource *location)
{
    m_owner.m_location = location;
}

void MemoryDetailVM::select(const QString &id)
{
    m_owner.m_selectedId = id;
    m_owner.m_confirmOpen = false;
    emit m_owner.confirmOpenChanged();
    CaptureRecord rec;
    if (m_owner.m_index)
        rec = m_owner.m_index->get(id);
    if (rec.id.isEmpty())
        rec.id = id;
    paintSelection(rec);
}

void MemoryDetailVM::clearSelection()
{
    m_owner.m_selectedId.clear();
    m_owner.m_confirmOpen = false;
    emit m_owner.confirmOpenChanged();
    paintSelection({});
}

bool MemoryDetailVM::setSelectedCaption(const QString &text)
{
    if (!m_owner.m_index || m_owner.m_selectedId.isEmpty())
        return false;
    if (!m_owner.m_index->setCaption(m_owner.m_selectedId, text))
        return false;
    paintSelection(m_owner.m_index->get(m_owner.m_selectedId));
    return true;
}

void MemoryDetailVM::paintSelection(const CaptureRecord &row)
{
    m_owner.m_selectedCaption = row.caption;
    m_owner.m_selectedKind = m_owner.m_copy.kindLabelOf(row.kind);
    m_owner.m_selectedSource = m_owner.m_copy.fileUrlOf(row);
    m_owner.m_selectedPoster = m_owner.m_copy.posterUrlOf(row);
    m_owner.m_selectedTranscript = row.transcript;
    m_owner.m_selectedDay = row.dayDate;
    m_owner.m_selectedWhen = memoriesWhenStamp(row.wallAt.isEmpty() ? row.shipAt : row.wallAt,
                               QStringLiteral("dddd, MMMM d, yyyy, h:mm AP"));
    m_owner.m_selectedWhere = whereLine(row);
    m_owner.m_durationLine = m_owner.m_copy.durationLineOf(row.durationMs, row.kind);
    m_owner.m_trashLeaveLine = m_owner.m_copy.leaveLineOf(row.trashAfter);
    m_owner.m_confidenceWord.clear();
    m_owner.m_reasonLine.clear();
    m_owner.m_dayChips.clear();
    m_owner.m_groupExtraCount = 0;
    for (const MemoryRowView &trayRow : m_owner.m_tray.rows()) {
        if (trayRow.id == row.id) {
            m_owner.m_confidenceWord = trayRow.confidenceWord;
            m_owner.m_reasonLine = trayRow.reasonLine;
            m_owner.m_dayChips = trayRow.dayChips;
            m_owner.m_groupExtraCount = trayRow.groupExtraCount;
            break;
        }
    }
    emit m_owner.selectionChanged();
    emit m_owner.purgeChanged();
}

QString MemoryDetailVM::whereLine(const CaptureRecord &rec) const
{
    // A place name wins. Otherwise the port day the picture is filed under.
    // Only when neither exists do we say the place is unknown - never coords.
    const QString place = rec.placeName.trimmed();
    if (!place.isEmpty())
        return place;
    const QDate day = QDate::fromString(rec.dayDate, Qt::ISODate);
    if (day.isValid())
        return m_owner.m_list.dayHeading(rec.dayDate);
    return m_owner.m_copy.placeUnknownLine();
}
