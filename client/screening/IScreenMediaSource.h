#pragma once

#include <QByteArray>
#include <QString>
#include <QVector>

/// Brief 19 PR 5. Where the gallery gets bytes from. `IScreenBackend` is handed
/// bytes and never opens a file (K2); something has to open the file, and this
/// is the one seam that does.
///
/// It exists as a seam rather than as a call to QFile because of K1 and K9: a
/// still is a read, but a clip has to be decoded at named timestamps, and
/// decoding links Multimedia, which Client must not. `FileScreenMedia` ships
/// the read; a decoder, when one exists, is an app-target implementation of
/// this interface exactly as `OnnxScreenBackend` is of `IScreenBackend`.
///
/// Every method fails by saying nothing, and saying nothing holds an item back
/// (K3). There is no answer this seam can give that turns into a pass.
class IScreenMediaSource
{
public:
    virtual ~IScreenMediaSource() = default;

    /// The whole file, or empty when there is nothing to read. Empty bytes are
    /// not a clean item: a backend cannot classify them, so the item is held.
    virtual QByteArray bytes(const QString &absolutePath) const = 0;

    /// The frames decoded at exactly the times `VideoSampler::sampleTimesMs`
    /// named, in that order. A source that cannot decode returns nothing, and
    /// an empty frame set holds the clip back rather than passing it.
    virtual QVector<QByteArray> frames(const QString &absolutePath,
                                       const QVector<int> &timesMs) const = 0;

    /// The times where the picture changes (K9). A source that cannot see them
    /// says nothing, which costs samples and can never cost a hold - so this
    /// one has a default and the two above do not.
    virtual QVector<int> sceneChangesMs(const QString &absolutePath) const
    {
        Q_UNUSED(absolutePath);
        return {};
    }
};
