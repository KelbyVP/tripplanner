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
    QString addPhotosLabel() const;
    QString videoLabel() const;
    QString voiceLabel() const;
    QString takePhotoLabel() const;
    QString takeVideoLabel() const;
    QString takeVoiceLabel() const;
    QString stopLabel() const;
    QString localOnlyLine() const;
    QString libraryLabel() const;
    QString backLabel() const;
    QString resetLabel() const;
    QString noteLabel() const;
    QString nextLabel() const;
    QString previousLabel() const;
    QString placeUnknownLine() const;
    QString doneLabel() const;
    QString allLabel() const;
    QString scopeLabel() const;
    QString enrollLabel() const;
    QString enrollPromptLine() const;
    QString confirmMatchLabel() const;
    QString bannerLine() const;
    QString approveDayLabel() const;
    QString chooseDayLabel() const;
    QString needsDayLabel() const;
    QString useForNextLabel() const;

    QString journalTabLabel() const;
    QString albumsTabLabel() const;
    QString purgeTabLabel() const;
    QString retroTabLabel() const;
    QString peopleTabLabel() const;
    QString personalScopeLabel() const;
    QString coupleScopeLabel() const;
    QString tripScopeLabel() const;
    QString personNamePlaceholder() const;
    QString findPersonLabel() const;

    QString draftJournalLabel() const;
    QString saveJournalLabel() const;
    QString journalEmptyLine() const;
    QString clockMinusHourLabel() const;
    QString clockMinusQuarterLabel() const;
    QString clockPlusQuarterLabel() const;
    QString clockPlusHourLabel() const;
    QString occasionTagHeading() const;

    QString purgeDayPassLabel() const;
    QString purgeTripPassLabel() const;
    QString purgeExecuteLabel() const;
    QString purgeOverrideLabel() const;
    QString purgeEmptyLine() const;

    QString newAlbumLabel() const;
    QString groupAudienceLabel() const;
    QString publicAudienceLabel() const;
    QString curateAlbumLabel() const;
    QString targetMinusLabel() const;
    QString targetPlusLabel() const;
    QString moveUpLabel() const;
    QString moveDownLabel() const;
    QString setHeroLabel() const;
    QString exportPdfLabel() const;
    QString exportPackLabel() const;
    QString exportWebLabel() const;
    QString revokeWebLabel() const;
    QString albumsEmptyLine() const;
    QString blurbVendorLabel() const;
    QString luluVendorLabel() const;
    QString printiqueVendorLabel() const;
    QString shutterflyVendorLabel() const;
    QString mixbookVendorLabel() const;
    QString artifactVendorLabel() const;

    QString previewAnniversaryLabel() const;
    QString spendReflectionLabel() const;
    QString unwornItemsLabel() const;
    QString topExcursionsLabel() const;
    QString cabinVerdictLabel() const;
    QString cashNoteLabel() const;
    QString lessonsLearnedLabel() const;
    QString saveRetroLabel() const;
    QString useNextTimeLabel() const;

    QString kindLabelOf(const QString &kind) const;
    QString durationLineOf(int durationMs, const QString &kind) const;
    QString fileUrlOf(const CaptureRecord &row) const;
    QString posterUrlOf(const CaptureRecord &row) const;
    QString leaveLineOf(const QString &trashAfter) const;
    QString safeFileUrl(const QString &url) const;

private:
    MemoriesViewModel &m_owner;
};
