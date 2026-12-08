#pragma once

namespace NotificationPermission {

constexpr int kAndroidTiramisuSdk = 33;

bool isGrantedForSdk(int sdkInt, bool runtimeGranted);
bool shouldRequestForSdk(int sdkInt, bool runtimeGranted, bool alreadyRequested);
bool isGranted();
bool ensureNotificationPermission();

} // namespace NotificationPermission
