#pragma once

#include <QString>

#include <functional>

/// One fail-closed protection seam for stored credentials.
///
/// On Windows every sealed value carries the `dpapi:` prefix and is protected
/// with CryptProtectData; a failed protect/unprotect returns false with an
/// explicit error and the caller writes nothing in the clear. On other builds
/// the platform codec is a non-wrapping identity codec so plaintext test and
/// development paths stay unchanged. Tests inject a codec to exercise the
/// wrapping and failure paths on every host.
class TokenCodec
{
public:
    using ProtectFn = std::function<bool(const QString &plain, QString *out, QString *error)>;
    using UnprotectFn = std::function<bool(const QString &stored, QString *out, QString *error)>;

    TokenCodec();
    TokenCodec(const QString &prefix, ProtectFn protect, UnprotectFn unprotect);

    static TokenCodec platform();

    const QString &prefix() const { return m_prefix; }
    bool wraps() const { return !m_prefix.isEmpty(); }
    bool isWrapped(const QString &value) const;

    /// Seals `plain` into `sealed`. An empty input succeeds with an empty
    /// output. When wrapping is active, a protection failure returns false,
    /// sets `error`, and leaves `sealed` empty so no plaintext fallback can be
    /// written by the caller.
    bool seal(const QString &plain, QString *sealed, QString *error = nullptr) const;

    /// Opens `stored` into `plain`. Legacy unwrapped values pass through. A
    /// wrapped value that cannot be decoded/decrypted fails closed with false
    /// and an explicit error and leaves `plain` empty.
    bool open(const QString &stored, QString *plain, QString *error = nullptr) const;

private:
    QString m_prefix;
    ProtectFn m_protect;
    UnprotectFn m_unprotect;
};
