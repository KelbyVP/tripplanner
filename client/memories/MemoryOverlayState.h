#pragma once

#include <QObject>

class MemoriesViewModel;

class MemoryOverlayState : public QObject
{
    Q_OBJECT
public:
    explicit MemoryOverlayState(MemoriesViewModel &owner) : QObject(nullptr), m_owner(owner) {}
    void confirmTrashSelected();
    void restoreSelected();
    void openTrash();
    void closeTrash();
    void openConfirm();
    void closeConfirm();
    // MemoryOverlayState 6
    void openSearch();
    void closeSearch();

private:
    MemoriesViewModel &m_owner;
};
