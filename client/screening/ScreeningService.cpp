#include "screening/ScreeningService.h"

ScreeningService::ScreeningService(IScreenBackend &backend)
    : m_backend(backend)
{
}

void ScreeningService::setTier0(const Tier0Screen *tier0)
{
    m_tier0 = tier0;
}

bool ScreeningService::ready() const
{
    return m_backend.ready();
}

ScreenModelKey ScreeningService::modelKey() const
{
    // K7, and the whole of the verdict cache's fail-closed argument. The cache
    // decides on the key alone, so an unready app must name no model here -
    // leaving that to each backend's good manners is a rule in prose that the
    // next backend has nothing stopping it from breaking, and the cost of
    // breaking it is a stored Proposed verdict handed back by an app that
    // cannot classify anything.
    if (!ready())
        return {};
    return m_backend.modelKey();
}

ScreenVerdict ScreeningService::screen(const QByteArray &image) const
{
    return screen(image, ScreenMetadata{});
}

ScreenVerdict ScreeningService::screen(const QByteArray &image,
                                       const ScreenMetadata &meta) const
{
    ScreenReading reading = m_backend.classify(image);
    if (m_tier0) {
        // Tier 0 contributes findings and nothing else. The state stays the
        // backend's, so a Tier 0 hit can never turn CannotClassify into
        // Classified, and the readiness argument below is untouched by it -
        // together that is why Tier 0 cannot fill the Proposed column (K7).
        reading.findings += m_tier0->findings(image, meta);
    }
    return verdictFrom(reading, m_backend.ready());
}

ScreenVerdict ScreeningService::screenClip(const QVector<QByteArray> &frames,
                                           const ScreenMetadata &meta) const
{
    // Asked once. A clip has one container and one shape, not one per sampled
    // frame, so re-asking per frame would be the same answer at N times the
    // cost - and would invite a per-frame metadata that no decoder can supply.
    const QVector<ScreenFinding> clipFindings =
        m_tier0 ? m_tier0->metadataFindings(meta) : QVector<ScreenFinding>{};

    if (frames.isEmpty()) {
        // Nobody decoded a frame, so nothing was classified and the clip is
        // held back. What the metadata said still names a reason: readiness
        // gates Proposed, never detection.
        ScreenReading unread;
        unread.findings = clipFindings;
        return verdictFrom(unread, m_backend.ready());
    }

    QVector<ScreenVerdict> perFrame;
    perFrame.reserve(frames.size());
    for (const QByteArray &frame : frames) {
        ScreenReading reading = m_backend.classify(frame);
        if (m_tier0)
            reading.findings += m_tier0->frameFindings(frame);
        reading.findings += clipFindings;
        perFrame.append(verdictFrom(reading, m_backend.ready()));
    }
    // K9. The worst frame decides the clip.
    return worstOf(perFrame);
}

ScreenVerdict ScreeningService::verdictFrom(const ScreenReading &reading, bool backendReady)
{
    ScreenVerdict verdict;
    verdict.classified = reading.state == ScreenReadingState::Classified;
    for (const ScreenFinding &finding : reading.findings) {
        if (!verdict.categories.contains(finding.category))
            verdict.categories.append(finding.category);
    }
    screenApplyWorstWins(verdict);
    // The only path to Proposed. The verdict is born HeldBack and stays there
    // unless all three hold, so a new condition can never be forgotten open.
    if (backendReady && verdict.classified && verdict.categories.isEmpty())
        verdict.outcome = ScreenOutcome::Proposed;
    return verdict;
}

ScreenVerdict ScreeningService::worst(const ScreenVerdict &a, const ScreenVerdict &b)
{
    ScreenVerdict out;
    // A clip is classified only when every frame of it was. One frame the
    // backend could not read leaves the clip unread, which is not clean.
    out.classified = a.classified && b.classified;
    out.categories = a.categories;
    for (ScreenCategory category : b.categories) {
        if (!out.categories.contains(category))
            out.categories.append(category);
    }
    // The one place a category is ranked, shared with verdictFrom. There is no
    // second severity comparison in the product for this one to drift from.
    screenApplyWorstWins(out);
    // Born HeldBack. A pass carries forward only when both sides passed and the
    // combined set still says nothing fired, so a verdict that contradicts
    // itself - Proposed while carrying a category, the same shape PR 1's row
    // loader refuses off disk - loses its pass here too.
    if (a.outcome == ScreenOutcome::Proposed && b.outcome == ScreenOutcome::Proposed
        && out.classified && out.categories.isEmpty()) {
        out.outcome = ScreenOutcome::Proposed;
    }
    return out;
}

ScreenVerdict ScreeningService::worstOf(const QVector<ScreenVerdict> &frames)
{
    // K3. No frames is no evidence, and no evidence has never meant clean.
    if (frames.isEmpty())
        return ScreenVerdict{};
    ScreenVerdict out = frames.first();
    for (int i = 1; i < frames.size(); ++i)
        out = worst(out, frames.at(i));
    return out;
}
