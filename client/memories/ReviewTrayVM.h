#pragma once

#include "capture/LibraryScanner.h"

#include <QDate>
#include <QObject>
#include <QString>
#include <QVector>

class CaptureController;

class QAbstractItemModel;

class MemoriesViewModel;

class ReviewTrayVM : public QObject
{
    Q_OBJECT
public:
    explicit ReviewTrayVM(MemoriesViewModel &owner) : QObject(nullptr), m_owner(owner) {}
    void setCapture(CaptureController *capture);
    void setOffers(const QVector<ScanOffer> &offers);
    void setLibraryAccess(LibraryAccess access);
    void setToday(const QDate &today);
    QAbstractItemModel *tray() const;
    int pendingCount() const;
    // ReviewTrayVM 6
    QString pendingBadge() const;
    QString pickerFallbackLine() const;
    void openTray();
    void closeTray();
    void dismissBanner();
    void togglePreselect(const QString &id);
    // ReviewTrayVM 12
    void expandGroup(const QString &groupId);
    void approveDay(const QString &dayDate);
    void chooseDay(const QString &id, const QString &dayDate);
    void useForNext(const QString &id, const QString &dayDate);
    void rebuildTray();

private:
    MemoriesViewModel &m_owner;
};
