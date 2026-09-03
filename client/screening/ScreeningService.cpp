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
