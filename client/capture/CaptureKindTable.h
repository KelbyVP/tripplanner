#pragma once

#include <QString>

/// Per-kind rows for the capture seam (seam spec §3.2b). This header owns the
/// kind lookups the shared spine reads - extension, MIME, backstop ticks,
/// refusal/success/stalled sentences, camera-kind - so the spine selects by
/// table instead of raw `kind ==` branches. A fourth media kind adds rows here
/// (plus any new default-false MediaSource verbs per the entry rule); it never
/// adds a parallel stack. Numbers and sentences are law: backstop stays
/// 150 x 50 ms for photo and 300 x 50 ms for voice/video; sentences migrate
/// byte-identical (seam spec §3.2 L5/L6/L8, drafts PR 2).
namespace CaptureKindTable {

inline int captureTickMs()
{
    return 50;
}

inline int clipCapMs()
{
    return 180000;
}

inline QString mimeForSuffix(const QString &suffix)
{
    const QString s = suffix.toLower();
    if (s == QLatin1String("png"))
        return QStringLiteral("image/png");
    if (s == QLatin1String("webp"))
        return QStringLiteral("image/webp");
    if (s == QLatin1String("heic") || s == QLatin1String("heif"))
        return QStringLiteral("image/heic");
    if (s == QLatin1String("mp4"))
        return QStringLiteral("video/mp4");
    if (s == QLatin1String("m4a"))
        return QStringLiteral("audio/mp4");
    if (s == QLatin1String("jpg") || s == QLatin1String("jpeg"))
        return QStringLiteral("image/jpeg");
    return {};
}

inline QString extForMime(const QString &mime)
{
    if (mime == QLatin1String("image/png"))
        return QStringLiteral(".png");
    if (mime == QLatin1String("image/webp"))
        return QStringLiteral(".webp");
    if (mime == QLatin1String("image/heic"))
        return QStringLiteral(".heic");
    if (mime == QLatin1String("video/mp4"))
        return QStringLiteral(".mp4");
    if (mime == QLatin1String("image/jpeg"))
        return QStringLiteral(".jpg");
    return {};
}

inline QString extForSuffix(const QString &suffix)
{
    return extForMime(mimeForSuffix(suffix));
}

inline QString kindForSuffix(const QString &suffix)
{
    const QString s = suffix.toLower();
    if (s == QLatin1String("jpg") || s == QLatin1String("jpeg"))
        return QStringLiteral("photo");
    if (s == QLatin1String("m4a"))
        return QStringLiteral("voice");
    if (s == QLatin1String("mp4"))
        return QStringLiteral("video");
    return {};
}

inline QString extFor(const QString &kind)
{
    if (kind == QLatin1String("voice"))
        return QStringLiteral(".m4a");
    if (kind == QLatin1String("video"))
        return QStringLiteral(".mp4");
    return QStringLiteral(".jpg");
}

inline QString mimeFor(const QString &kind)
{
    if (kind == QLatin1String("voice"))
        return QStringLiteral("audio/mp4");
    if (kind == QLatin1String("video"))
        return QStringLiteral("video/mp4");
    return QStringLiteral("image/jpeg");
}

/// Saving-tick backstop in ticks of 50 ms. Photo waits 7.5 s (150 ticks);
/// voice/video keep the 15 s recorder-finalization window (300). Anything the
/// table does not know keeps the longer window, as the spine did before it.
inline int backstopTicks(const QString &kind)
{
    if (kind == QLatin1String("photo"))
        return 150;
    return 300;
}

/// Permission/park-refusal wording, camera vs mic (seam spec §3.2 L6,
/// byte-identical). Unknown kinds were never camera kinds on the spine, so
/// they keep the mic sentence.
inline QString refusalSentence(const QString &kind)
{
    if (kind == QLatin1String("photo") || kind == QLatin1String("video"))
        return QStringLiteral("Need the camera");
    return QStringLiteral("Need the mic");
}

/// Stall wording for the timed-out empty-take leg (seam spec §3.2 L1, folded
/// into the table). Only the photo names the stall; other kinds fall through
/// to the refusal sentence.
inline QString stalledSentence(const QString &kind)
{
    if (kind == QLatin1String("photo"))
        return QStringLiteral("Camera stalled");
    return QString();
}

/// Commit success sentences (seam spec §3.2 L8). The first-save sentence
/// ("Saved to you only.") is not a kind row; the spine keeps it.
inline QString successSentence(const QString &kind)
{
    if (kind == QLatin1String("voice"))
        return QStringLiteral("Voice saved");
    if (kind == QLatin1String("photo"))
        return QStringLiteral("Photo saved");
    return QStringLiteral("Video saved");
}

/// Camera-kind for state restore and empty-take UI (seam spec §3.2 L9): photo
/// and video return to the preview/denied camera states; voice goes idle.
inline bool isCameraKind(const QString &kind)
{
    return kind == QLatin1String("photo") || kind == QLatin1String("video");
}

} // namespace CaptureKindTable
