#pragma once

#include "screening/IScreenBackend.h"
#include "screening/IScreenFaceOracle.h"
#include "screening/ScreenPrompts.h"

#include <QByteArray>
#include <QMutex>
#include <QString>

#include <atomic>
#include <memory>
#include <optional>

/// Brief 19 PR 2. The production screening backend: CLIP ViT-B/32's image
/// encoder, int8, scored zero-shot against the committed prompt table.
///
/// Compiled into TripPlannerApp only, exactly as OnnxFaceBackend and
/// OcecEyeBackend are, and behind BOTH TP_HAS_ORT and TP_HAS_SCREEN_MODEL.
/// Neither define alone is enough: an ONNX Runtime with no weights has nothing
/// to run, and weights with no runtime cannot be run. ctest injects a fake.
///
/// It decides nothing itself. The table, the preprocessing and the normalizing
/// are ScreenPrompts' and ScreenImagePrep's, which the client gate measures;
/// this file holds a session and a tensor run, and is coverage-skipped by name
/// as the other two ORT backends are. Anything moved into here stops being
/// measured, so nothing should be.
///
/// Coverage-skipped is not the same as unexecuted, and for one commit it was
/// both. client/tests/tst_screen_backend.cpp compiles this file with NEITHER
/// define and runs the arm that ships: ready() false, CannotClassify for every
/// still, and a refusal sentence that names the fault. Without it, turning that
/// `return false` into `return true` left the whole gate green while making
/// Proposed reachable with no model behind it. Keep that test building this
/// file - it is the only thing standing under the no-model arm.
///
/// Every failure is ready() == false or CannotClassify, never a lower score.
/// A missing model, a model whose sha256 does not match the table's, a table
/// that will not parse, a still that will not decode, an embedding of the wrong
/// shape - each of them holds the item back. There is no degraded mode (K3, K7).
class OnnxScreenBackend : public IScreenBackend
{
public:
    /// `modelDir` is a source-tree directory for a desktop run. Left empty, the
    /// files are found in the qrc by name, which is what a device has.
    explicit OnnxScreenBackend(const QString &modelDir = {});
    ~OnnxScreenBackend() override;

    bool ready() const override;
    ScreenReading classify(const QByteArray &image) override;

    /// Brief 19 PR 6. The three parts a stored verdict is keyed on: the weights
    /// file's name, the sha256 the prompt table was built against (which
    /// `ready()` has already proved is the sha of the weights actually on this
    /// device), and the table's own version. Empty unless ready, so a build that
    /// cannot classify can never validate a verdict somebody else left behind.
    ScreenModelKey modelKey() const override;

    /// The face half of OtherChildren (K8). Optional; with none installed the
    /// category fires on the image alone.
    void setFaceOracle(const IScreenFaceOracle *oracle);

    /// Why this backend is not ready, empty when it is. For the pipeline log
    /// and for a person reading it - "screen_prompts model_sha256 is not 64
    /// lower-case hex digits" is a fixable sentence; a silent false is not.
    QString refuseReason() const;
    void logRefusalOnce() const;

    static QString modelFileNameStatic();
    static QString promptsFileNameStatic();

private:
    struct SharedState {
        std::shared_ptr<std::atomic<bool>> cancelled{std::make_shared<std::atomic<bool>>(false)};
        mutable QMutex whyMutex;
        QString why;
    };

    QString m_modelPath;
    QString m_promptsPath;
    std::shared_ptr<SharedState> m_state{std::make_shared<SharedState>()};
    std::optional<ScreenPrompts> m_prompts;
    const IScreenFaceOracle *m_oracle{nullptr};
};
