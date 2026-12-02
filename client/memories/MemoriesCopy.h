#pragma once

#include <QObject>
#include <QString>
#include "media/CaptureRecord.h"

class MemoriesViewModel;

class MemoriesCopy : public QObject
{
    Q_OBJECT
public:
    explicit MemoriesCopy(MemoriesViewModel &owner) : QObject(nullptr), m_owner(owner) {}
    QString keepLabel() const;
    QString trashAction() const;
    QString confirmLabel() const;
    QString restoreLabel() const;
    QString captionLabel() const;
    QString photoLabel() const;
    // MemoriesCopy 6
    QString addPhotosLabel() const;
    QString videoLabel() const;
    QString voiceLabel() const;
    QString takePhotoLabel() const;
    QString takeVideoLabel() const;
    QString takeVoiceLabel() const;
    // MemoriesCopy 12
    QString stopLabel() const;
    QString localOnlyLine() const;
    QString libraryLabel() const;
    QString backLabel() const;
    QString resetLabel() const;
    QString noteLabel() const;
    // MemoriesCopy 18
    QString nextLabel() const;
    QString previousLabel() const;
    QString placeUnknownLine() const;
    QString doneLabel() const;
    QString allLabel() const;
    QString scopeLabel() const;
    // MemoriesCopy 24
    QString enrollLabel() const;
    QString enrollPromptLine() const;
    QString confirmMatchLabel() const;
    QString bannerLine() const;
    QString approveDayLabel() const;
    QString chooseDayLabel() const;
    // MemoriesCopy 30
    QString needsDayLabel() const;
    QString useForNextLabel() const;
    QString kindLabelOf(const QString &kind) const;
    QString durationLineOf(int durationMs, const QString &kind) const;
    QString fileUrlOf(const CaptureRecord &row) const;
    QString posterUrlOf(const CaptureRecord &row) const;
    // MemoriesCopy 36
    QString leaveLineOf(const QString &trashAfter) const;
    QString safeFileUrl(const QString &url) const;

private:
    MemoriesViewModel &m_owner;
};
