#include "screening/Tier0Screen.h"

#include "capture/EyeState.h"

void Tier0Screen::setEyeState(const EyeState *eyes)
{
    m_eyes = eyes;
}

QVector<ScreenFinding> Tier0Screen::findings(const QByteArray &image,
                                             const ScreenMetadata &meta) const
{
    // Severity order, so the caller gets them worst first even before
    // screenApplyWorstWins sorts the merged set. Composed from the two halves,
    // so a still and a video frame run the same rule bodies.
    QVector<ScreenFinding> out = metadataFindings(meta);
    out += frameFindings(image);
    return out;
}

QVector<ScreenFinding> Tier0Screen::metadataFindings(const ScreenMetadata &meta) const
{
    QVector<ScreenFinding> out;
    if (screenIsScreenshot(meta))
        out.append(ScreenFinding{ScreenCategory::Screenshot, 1.0f});
    return out;
}

QVector<ScreenFinding> Tier0Screen::frameFindings(const QByteArray &image) const
{
    QVector<ScreenFinding> out;
    if (m_eyes && m_eyes->hasClosedEye(image))
        out.append(ScreenFinding{ScreenCategory::Unflattering, 1.0f});
    return out;
}
