#pragma once

#include "screening/IScreenMediaSource.h"

/// Brief 19 PR 5. The source that ships: it reads a file off this device and
/// decodes no video.
///
/// A clip therefore hands the service no frames, and no frames is held back
/// (K3) - which is the honest state, because nothing in the tree decodes video
/// yet. The alternative shapes were both worse: screening a clip's poster and
/// calling the clip screened would claim a whole video was read from one frame,
/// and passing a clip unread would be the fail-open default the entire brief
/// exists to prevent. Installing a real decoder is a swap of this class for an
/// app-target one; nothing above it changes.
class FileScreenMedia : public IScreenMediaSource
{
public:
    /// Reads the whole file. A path that is empty, missing or unreadable is
    /// empty bytes, never a throw and never a partial read.
    QByteArray bytes(const QString &absolutePath) const override;

    /// No decoder, so no frames, whatever times were asked for.
    QVector<QByteArray> frames(const QString &absolutePath,
                               const QVector<int> &timesMs) const override;
};
