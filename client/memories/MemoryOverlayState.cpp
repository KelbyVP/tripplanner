#include "memories/MemoryOverlayState.h"
#include "memories/MemoriesViewModel.h"

void MemoryOverlayState::confirmTrashSelected()
{
    if (!m_owner.m_index || m_owner.m_selectedId.isEmpty())
        return;
    if (m_owner.m_index->isProtected(m_owner.m_selectedId))
        return;
    m_owner.m_index->confirmTrash(m_owner.m_selectedId);
    m_owner.m_confirmOpen = false;
    emit m_owner.confirmOpenChanged();
    m_owner.m_detail.clearSelection();
    m_owner.m_list.rebuild();
}

void MemoryOverlayState::restoreSelected()
{
    if (!m_owner.m_index || m_owner.m_selectedId.isEmpty())
        return;
    m_owner.m_index->restore(m_owner.m_selectedId);
    m_owner.m_list.rebuild();
    m_owner.m_detail.paintSelection(m_owner.m_index->get(m_owner.m_selectedId));
}

void MemoryOverlayState::openTrash()
{
    m_owner.m_trashOpen = true;
    emit m_owner.trashOpenChanged();
    m_owner.m_detail.clearSelection();
}

void MemoryOverlayState::closeTrash()
{
    m_owner.m_trashOpen = false;
    emit m_owner.trashOpenChanged();
    m_owner.m_detail.clearSelection();
}

void MemoryOverlayState::openConfirm()
{
    m_owner.m_confirmOpen = true;
    emit m_owner.confirmOpenChanged();
}

void MemoryOverlayState::closeConfirm()
{
    m_owner.m_confirmOpen = false;
    emit m_owner.confirmOpenChanged();
}

void MemoryOverlayState::openSearch()
{
    if (m_owner.m_trayOpen)
        m_owner.m_review.closeTray();
    m_owner.m_searchOpen = true;
    emit m_owner.searchOpenChanged();
}

void MemoryOverlayState::closeSearch()
{
    if (!m_owner.m_searchOpen)
        return;
    m_owner.m_searchOpen = false;
    emit m_owner.searchOpenChanged();
}
