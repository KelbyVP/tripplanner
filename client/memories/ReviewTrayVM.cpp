#include "memories/ReviewTrayVM.h"
#include "memories/MemoriesViewModel.h"
#include "memories/MemoriesFormat.h"
#include "capture/CaptureController.h"
#include <algorithm>

void ReviewTrayVM::setCapture(CaptureController *capture)
{
    m_owner.m_capture = capture;
    if (m_owner.m_capture)
        setOffers(m_owner.m_capture->rankedOffers());
}

void ReviewTrayVM::setOffers(const QVector<ScanOffer> &offers)
{
    m_owner.m_offers = offers;
    if (m_owner.m_preselected.isEmpty()) {
        for (const ScanOffer &offer : m_owner.m_offers) {
            if (offer.group.ids.size() <= 1)
                m_owner.m_preselected.insert(offer.key);
            else if (!offer.group.suggestedId.isEmpty())
                m_owner.m_preselected.insert(offer.group.suggestedId);
            else if (!offer.suggestion.suggestedId.isEmpty())
                m_owner.m_preselected.insert(offer.suggestion.suggestedId);
        }
    }
    rebuildTray();
}

void ReviewTrayVM::setLibraryAccess(LibraryAccess access)
{
    m_owner.m_access = access;
    emit m_owner.trayChanged();
}

void ReviewTrayVM::setToday(const QDate &today)
{
    m_owner.m_today = today;
    rebuildTray();
    m_owner.m_studio.syncRetro();
}

QAbstractItemModel *ReviewTrayVM::tray() const
{
    return const_cast<MemoryListModel *>(&m_owner.m_tray);
}

int ReviewTrayVM::pendingCount() const
{
    return m_owner.m_offers.size();
}

QString ReviewTrayVM::pendingBadge() const
{
    const int n = pendingCount();
    return n > 0 ? QString::number(n) : QString();
}

QString ReviewTrayVM::pickerFallbackLine() const
{
    if (m_owner.m_access == LibraryAccess::Full)
        return {};
    if (!m_owner.m_pickerFallbackShown)
        return {};
    return QStringLiteral("Pick photos yourself.");
}

void ReviewTrayVM::openTray()
{
    if (m_owner.m_searchOpen) {
        m_owner.m_searchOpen = false;
        emit m_owner.searchOpenChanged();
    }
    m_owner.m_trayOpen = true;
    m_owner.m_pickerFallbackShown = true;
    emit m_owner.trayOpenChanged();
    emit m_owner.trayChanged();
}

void ReviewTrayVM::closeTray()
{
    if (!m_owner.m_trayOpen)
        return;
    m_owner.m_trayOpen = false;
    emit m_owner.trayOpenChanged();
}

void ReviewTrayVM::dismissBanner()
{
    m_owner.m_bannerSeenDay = m_owner.m_today;
    m_owner.m_bannerSeenCount = pendingCount();
    m_owner.m_bannerVisible = false;
    emit m_owner.bannerChanged();
}

void ReviewTrayVM::togglePreselect(const QString &id)
{
    if (m_owner.m_preselected.contains(id))
        m_owner.m_preselected.remove(id);
    else
        m_owner.m_preselected.insert(id);
    rebuildTray();
}

void ReviewTrayVM::expandGroup(const QString &groupId)
{
    m_owner.m_expandedGroups.insert(groupId);
    rebuildTray();
}

void ReviewTrayVM::approveDay(const QString &dayDate)
{
    if (!m_owner.m_capture)
        return;
    for (const ScanOffer &offer : m_owner.m_offers) {
        if (!m_owner.m_preselected.contains(offer.key))
            continue;
        const QString day = offer.bind.needsDay ? QString() : offer.bind.dayDate;
        if (day != dayDate && !(dayDate.isEmpty() && offer.bind.needsDay))
            continue;
        m_owner.m_capture->approve(offer.key);
    }
    if (m_owner.m_capture)
        setOffers(m_owner.m_capture->rankedOffers());
    m_owner.m_list.rebuild();
}

void ReviewTrayVM::chooseDay(const QString &id, const QString &dayDate)
{
    if (id.isEmpty() || !memoriesIsIsoDay(dayDate))
        return;
    for (ScanOffer &offer : m_owner.m_offers) {
        if (offer.key != id)
            continue;
        offer.bind.dayDate = dayDate;
        offer.bind.needsDay = false;
        break;
    }
    if (m_owner.m_useForNextLeft > 0 && m_owner.m_useForNextDay == dayDate) {
        --m_owner.m_useForNextLeft;
    }
    rebuildTray();
}

void ReviewTrayVM::useForNext(const QString &id, const QString &dayDate)
{
    if (!memoriesIsIsoDay(dayDate))
        return;
    m_owner.m_useForNextDay = dayDate;
    m_owner.m_useForNextLeft = 7;
    chooseDay(id, dayDate);
    int applied = 1;
    for (ScanOffer &offer : m_owner.m_offers) {
        if (applied >= 7)
            break;
        if (offer.key == id)
            continue;
        if (!offer.bind.needsDay)
            continue;
        offer.bind.dayDate = dayDate;
        offer.bind.needsDay = false;
        ++applied;
    }
    m_owner.m_useForNextLeft = 0;
    rebuildTray();
}

void ReviewTrayVM::rebuildTray()
{
    // Step 8 (v2 finding 10): the tray is flat - one row per offer, no day
    // headers. Each row paints the picture, a US weekday, and Back, and
    // nothing else: no confidence word, no reason line, no day chips, no
    // use-for-next, no share gate.
    QVector<MemoryRowView> rows;
    QVector<ScanOffer> dated;
    QVector<ScanOffer> needs;
    for (const ScanOffer &offer : m_owner.m_offers) {
        if (offer.bind.needsDay)
            needs.append(offer);
        else
            dated.append(offer);
    }
    std::sort(dated.begin(), dated.end(), [](const ScanOffer &a, const ScanOffer &b) {
        return a.bind.dayDate > b.bind.dayDate;
    });
    auto appendOffer = [&](const ScanOffer &offer, bool needsDay) {
        const QString groupId = offer.group.ids.size() > 1 ? offer.group.ids.join(QLatin1Char(','))
                                                          : QString();
        const bool expanded = groupId.isEmpty() || m_owner.m_expandedGroups.contains(groupId);
        const bool suggested = offer.group.suggestedId == offer.key
            || offer.suggestion.suggestedId == offer.key
            || offer.group.ids.size() <= 1;
        if (!expanded && !suggested)
            return;
        MemoryRowView row;
        row.id = offer.key;
        row.kind = offer.item.kind;
        row.dayDate = offer.bind.dayDate;
        row.preselected = m_owner.m_preselected.contains(offer.key);
        row.groupId = groupId;
        row.groupExtraCount = offer.group.ids.size() > 1 ? offer.group.ids.size() - 1 : 0;
        if (row.groupExtraCount > 0)
            row.groupExtraLine = QLatin1Char('+') + QString::number(row.groupExtraCount);
        row.needsDay = needsDay;
        row.confidenceWord = offer.shortlist.confidenceWord;
        row.reasonLine = offer.shortlist.reasonLine;
        row.plainDays = offer.shortlist.plainDays;
        if (offer.shortlist.confidenceWord == QLatin1String("Cannot tell"))
            row.confidenceWord = QStringLiteral("Cannot tell");
        else {
            for (const ShortlistChip &chip : offer.shortlist.chips)
                row.dayChips.append(chip.dayDate);
        }
        // The picture is the scan's chip replica (D-19): a 64 px JPEG kept for
        // exactly this kind of chip painting, never a detector input. Carried
        // as a data URL so the row needs no file on this app's disk.
        if (!offer.item.thumbnail.isEmpty()) {
            row.source = QStringLiteral("data:image/jpeg;base64,")
                + QString::fromLatin1(offer.item.thumbnail.toBase64());
        }
        rows.append(row);
    };
    for (const ScanOffer &offer : dated)
        appendOffer(offer, false);
    for (const ScanOffer &offer : needs)
        appendOffer(offer, true);
    m_owner.m_tray.setRows(rows);
    if (pendingCount() <= 0)
        m_owner.m_bannerVisible = false;
    else if (!m_owner.m_bannerVisible)
        m_owner.m_bannerVisible = m_owner.m_banner.shouldShow(m_owner.m_today, pendingCount(), m_owner.m_bannerSeenDay,
                                               m_owner.m_bannerSeenCount);
    emit m_owner.trayChanged();
    emit m_owner.bannerChanged();
}
