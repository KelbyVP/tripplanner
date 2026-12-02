#pragma once

#include <QObject>
#include <QString>

class ScreeningService;

class MemoriesViewModel;

class ShareGate : public QObject
{
    Q_OBJECT
public:
    explicit ShareGate(MemoriesViewModel &owner) : QObject(nullptr), m_owner(owner) {}
    static void setProduction(const ScreeningService *screening);
    static const ScreeningService *production();
    QString shareDayLabel() const;
    bool shareDayEnabled() const;
    QString shareDayBlockedLine() const;
    void setScreening(const ScreeningService *screening);
    // ShareGate 6
    void shareDay(const QString &dayDate);

private:
    MemoriesViewModel &m_owner;
};
