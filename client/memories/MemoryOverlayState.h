#pragma once

#include <QObject>
#include <QString>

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
    void openSearch();
    void closeSearch();
    QString trashWarningLine() const;

private:
    MemoriesViewModel &m_owner;
};
