#pragma once

#include <QString>

/// OS camera and microphone consent. Desktop builds answer granted and
/// request nothing; Android asks QtAndroidPrivate.
namespace CameraPermissions {

bool granted(const QString &perm);
void request(const QString &perm);

} // namespace CameraPermissions
