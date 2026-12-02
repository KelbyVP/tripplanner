#pragma once

#include <QObject>
#include <QString>

class DriveBackupController;
class DriveSignIn;

class MemoriesViewModel;

class MemoriesBackupVM : public QObject
{
    Q_OBJECT
public:
    explicit MemoriesBackupVM(MemoriesViewModel &owner) : QObject(nullptr), m_owner(owner) {}
    QString connectDriveLabel() const;
    QString notNowLabel() const;
    QString noOffPhoneCopyLine() const;
    bool driveConnected() const;
    QString driveSpaceLine() const;
    void setDriveBackup(DriveBackupController *backup);
    // MemoriesBackupVM 6
    void setDriveSignIn(DriveSignIn *signIn);
    void connectDrive();
    void notNow();

private:
    MemoriesViewModel &m_owner;
};
