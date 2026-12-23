#include "memories/MemoriesCopy.h"
#include "memories/MemoriesViewModel.h"
#include <QLocale>
#include <QDateTime>
#include <QDir>
#include <QUrl>

QString MemoriesCopy::keepLabel() const { return QStringLiteral("Keep"); }
QString MemoriesCopy::trashAction() const { return QStringLiteral("Trash"); }
QString MemoriesCopy::confirmLabel() const { return QStringLiteral("Confirm"); }
QString MemoriesCopy::restoreLabel() const { return QStringLiteral("Restore"); }
QString MemoriesCopy::captionLabel() const { return QStringLiteral("Add a label"); }
QString MemoriesCopy::photoLabel() const { return QStringLiteral("Photo"); }
QString MemoriesCopy::addPhotosLabel() const { return QStringLiteral("Add photos"); }
QString MemoriesCopy::videoLabel() const { return QStringLiteral("Video"); }
QString MemoriesCopy::voiceLabel() const { return QStringLiteral("Voice"); }
QString MemoriesCopy::takePhotoLabel() const { return QStringLiteral("Take photo"); }
QString MemoriesCopy::takeVideoLabel() const { return QStringLiteral("Take video"); }
QString MemoriesCopy::takeVoiceLabel() const { return QStringLiteral("Talk"); }
QString MemoriesCopy::stopLabel() const { return QStringLiteral("Stop"); }
QString MemoriesCopy::localOnlyLine() const { return QStringLiteral("Pictures live only in this app"); }
QString MemoriesCopy::libraryLabel() const { return QStringLiteral("Library"); }
QString MemoriesCopy::backLabel() const { return QStringLiteral("Back"); }
QString MemoriesCopy::resetLabel() const { return QStringLiteral("Reset"); }
QString MemoriesCopy::noteLabel() const { return QStringLiteral("Note"); }
QString MemoriesCopy::nextLabel() const { return QStringLiteral("Next"); }
QString MemoriesCopy::previousLabel() const { return QStringLiteral("Previous"); }
QString MemoriesCopy::placeUnknownLine() const { return QStringLiteral("Place unknown"); }
QString MemoriesCopy::doneLabel() const { return QStringLiteral("Done"); }
QString MemoriesCopy::allLabel() const { return QStringLiteral("All"); }
QString MemoriesCopy::scopeLabel() const { return QStringLiteral("Scope"); }
QString MemoriesCopy::enrollLabel() const { return QStringLiteral("Enroll"); }
QString MemoriesCopy::enrollPromptLine() const { return QStringLiteral("Pick five photos."); }
QString MemoriesCopy::confirmMatchLabel() const { return QStringLiteral("Correct"); }
QString MemoriesCopy::bannerLine() const { return QStringLiteral("New photos to review."); }
QString MemoriesCopy::approveDayLabel() const { return QStringLiteral("Approve day"); }
QString MemoriesCopy::chooseDayLabel() const { return QStringLiteral("Choose a day"); }
QString MemoriesCopy::needsDayLabel() const { return QStringLiteral("Needs a day"); }
QString MemoriesCopy::useForNextLabel() const { return QStringLiteral("Use for the next 7 items"); }

QString MemoriesCopy::journalTabLabel() const { return QStringLiteral("Journal"); }
QString MemoriesCopy::albumsTabLabel() const { return QStringLiteral("Albums"); }
QString MemoriesCopy::purgeTabLabel() const { return QStringLiteral("Purge"); }
QString MemoriesCopy::retroTabLabel() const { return QStringLiteral("Retro"); }
QString MemoriesCopy::peopleTabLabel() const { return QStringLiteral("People"); }
QString MemoriesCopy::personalScopeLabel() const { return QStringLiteral("Personal"); }
QString MemoriesCopy::coupleScopeLabel() const { return QStringLiteral("Couple"); }
QString MemoriesCopy::tripScopeLabel() const { return QStringLiteral("Trip"); }
QString MemoriesCopy::personNamePlaceholder() const { return QStringLiteral("Person name"); }
QString MemoriesCopy::findPersonLabel() const { return QStringLiteral("Find"); }

QString MemoriesCopy::draftJournalLabel() const { return QStringLiteral("Draft entry"); }
QString MemoriesCopy::saveJournalLabel() const { return QStringLiteral("Save entry"); }
QString MemoriesCopy::journalEmptyLine() const { return QStringLiteral("No trip days yet."); }
QString MemoriesCopy::clockMinusHourLabel() const { return QStringLiteral("-1h"); }
QString MemoriesCopy::clockMinusQuarterLabel() const { return QStringLiteral("-15m"); }
QString MemoriesCopy::clockPlusQuarterLabel() const { return QStringLiteral("+15m"); }
QString MemoriesCopy::clockPlusHourLabel() const { return QStringLiteral("+1h"); }
QString MemoriesCopy::occasionTagHeading() const { return QStringLiteral("Occasion links"); }

QString MemoriesCopy::purgeDayPassLabel() const { return QStringLiteral("Day pass"); }
QString MemoriesCopy::purgeTripPassLabel() const { return QStringLiteral("Trip pass"); }
QString MemoriesCopy::purgeExecuteLabel() const { return QStringLiteral("Move to trash"); }
QString MemoriesCopy::purgeOverrideLabel() const { return QStringLiteral("Purge without backup"); }
QString MemoriesCopy::purgeEmptyLine() const { return QStringLiteral("Nothing proposed for purge."); }

QString MemoriesCopy::newAlbumLabel() const { return QStringLiteral("New album"); }
QString MemoriesCopy::groupAudienceLabel() const { return QStringLiteral("Group"); }
QString MemoriesCopy::publicAudienceLabel() const { return QStringLiteral("Public safe"); }
QString MemoriesCopy::curateAlbumLabel() const { return QStringLiteral("Auto-curate"); }
QString MemoriesCopy::targetMinusLabel() const { return QStringLiteral("-5"); }
QString MemoriesCopy::targetPlusLabel() const { return QStringLiteral("+5"); }
QString MemoriesCopy::moveUpLabel() const { return QStringLiteral("Up"); }
QString MemoriesCopy::moveDownLabel() const { return QStringLiteral("Down"); }
QString MemoriesCopy::setHeroLabel() const { return QStringLiteral("Set hero"); }
QString MemoriesCopy::exportPdfLabel() const { return QStringLiteral("Export PDF"); }
QString MemoriesCopy::exportPackLabel() const { return QStringLiteral("Editor pack"); }
QString MemoriesCopy::exportWebLabel() const { return QStringLiteral("Web album"); }
QString MemoriesCopy::revokeWebLabel() const { return QStringLiteral("Revoke link"); }
QString MemoriesCopy::albumsEmptyLine() const { return QStringLiteral("No albums yet."); }
QString MemoriesCopy::blurbVendorLabel() const { return QStringLiteral("Blurb 10x8"); }
QString MemoriesCopy::luluVendorLabel() const { return QStringLiteral("Lulu 11x8.5"); }
QString MemoriesCopy::printiqueVendorLabel() const { return QStringLiteral("Printique 10x8"); }
QString MemoriesCopy::shutterflyVendorLabel() const { return QStringLiteral("Shutterfly"); }
QString MemoriesCopy::mixbookVendorLabel() const { return QStringLiteral("Mixbook"); }
QString MemoriesCopy::artifactVendorLabel() const { return QStringLiteral("Artifact Uprising"); }

QString MemoriesCopy::previewAnniversaryLabel() const { return QStringLiteral("Preview anniversary"); }
QString MemoriesCopy::spendReflectionLabel() const { return QStringLiteral("Planned vs actual spend"); }
QString MemoriesCopy::unwornItemsLabel() const { return QStringLiteral("Packed and never worn"); }
QString MemoriesCopy::topExcursionsLabel() const { return QStringLiteral("Excursions and ratings"); }
QString MemoriesCopy::cabinVerdictLabel() const { return QStringLiteral("Cabin verdict"); }
QString MemoriesCopy::cashNoteLabel() const { return QStringLiteral("Cash per country"); }
QString MemoriesCopy::lessonsLearnedLabel() const { return QStringLiteral("Notes for next trip"); }
QString MemoriesCopy::saveRetroLabel() const { return QStringLiteral("Save notes"); }
QString MemoriesCopy::useNextTimeLabel() const { return QStringLiteral("Use this next time"); }

QString MemoriesCopy::kindLabelOf(const QString &kind) const
{
    if (kind == QLatin1String("video"))
        return videoLabel();
    if (kind == QLatin1String("voice"))
        return voiceLabel();
    if (kind == QLatin1String("note"))
        return noteLabel();
    if (kind == QLatin1String("photo"))
        return photoLabel();
    return {};
}

QString MemoriesCopy::durationLineOf(int durationMs, const QString &kind) const
{
    if (durationMs <= 0)
        return kindLabelOf(kind);
    const int secs = durationMs / 1000;
    const int mins = secs / 60;
    const int rem = secs % 60;
    if (mins <= 0)
        return QString::number(secs) + QLatin1Char('s');
    return QString::number(mins) + QLatin1Char('m')
        + QString::number(rem).rightJustified(2, QLatin1Char('0'));
}

QString MemoriesCopy::fileUrlOf(const CaptureRecord &row) const
{
    const QString root = m_owner.m_index ? m_owner.m_index->mediaRoot() : QString();
    if (root.isEmpty() || row.path.isEmpty())
        return {};
    return safeFileUrl(QUrl::fromLocalFile(QDir(root).filePath(row.path)).toString());
}

QString MemoriesCopy::posterUrlOf(const CaptureRecord &row) const
{
    const QString root = m_owner.m_index ? m_owner.m_index->mediaRoot() : QString();
    if (root.isEmpty() || row.poster.isEmpty())
        return {};
    return safeFileUrl(QUrl::fromLocalFile(QDir(root).filePath(row.poster)).toString());
}

QString MemoriesCopy::leaveLineOf(const QString &trashAfter) const
{
    if (trashAfter.isEmpty())
        return {};
    const QDateTime at = QDateTime::fromString(trashAfter, Qt::ISODate);
    if (!at.isValid())
        return {};
    return QStringLiteral("Removed ")
        + QLocale(QLocale::English, QLocale::UnitedStates).toString(at.date(), QStringLiteral("dddd, MMMM d"));
}

QString MemoriesCopy::safeFileUrl(const QString &url) const
{
    if (url.isEmpty())
        return {};
    if (!url.startsWith(QLatin1String("file:")))
        return {};
    return url;
}
