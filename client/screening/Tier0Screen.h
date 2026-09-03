#pragma once

#include "screening/MetadataScreenRule.h"
#include "screening/ScreenVerdict.h"

#include <QByteArray>
#include <QVector>

class EyeState;

/// Brief 19 K6. The two categories reachable with what is already in the tree:
/// Screenshot from metadata alone, and Unflattering from the OCEC open/closed
/// eye path Brief 15 PR 9 vendored and wired. No new model, no second copy of
/// either - the ONNX half stays app-target only behind TP_HAS_ORT and reaches
/// this class as an EyeState the composition root already builds.
///
/// K7 is the reason this is not an IScreenBackend. Tier 0 hands back findings
/// and nothing else: it cannot report a state, so it can never say an item was
/// classified, can never make the app ready, and can never move an item toward
/// Proposed. It can only add a reason to an item that is being held back.
class Tier0Screen
{
public:
    /// The eye path, or nothing. Null until a caller installs one, and then
    /// Unflattering simply never fires - a missing model is silence, which in
    /// this brief is never the same as a pass.
    void setEyeState(const EyeState *eyes);

    /// Findings only, worst-wins and the outcome staying with ScreeningService
    /// (K5). Neither rule scores: they answer yes or no, and Brief 18 K29 keeps
    /// a percentage off the screen anyway.
    ///
    /// The two halves below are this one, split where a video clip needs them
    /// split (K9). A still is one frame and one set of metadata, so it asks
    /// both at once.
    QVector<ScreenFinding> findings(const QByteArray &image,
                                    const ScreenMetadata &meta) const;

    /// The screenshot rule. A question about the item, not about a frame - it
    /// takes no image, so a clip asks it once over its own container and shape
    /// rather than once per sampled frame.
    QVector<ScreenFinding> metadataFindings(const ScreenMetadata &meta) const;

    /// The eye rule. A question about one frame, so a clip asks it of every
    /// frame the sampler named and the worst answer decides (K9).
    QVector<ScreenFinding> frameFindings(const QByteArray &image) const;

private:
    const EyeState *m_eyes{nullptr};
};
