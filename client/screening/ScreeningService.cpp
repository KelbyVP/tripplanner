#include "screening/ScreeningService.h"

ScreeningService::ScreeningService(IScreenBackend &backend)
    : m_backend(backend)
{
}

bool ScreeningService::ready() const
{
    return m_backend.ready();
}

ScreenVerdict ScreeningService::screen(const QByteArray &image) const
{
    return verdictFrom(m_backend.classify(image), m_backend.ready());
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
