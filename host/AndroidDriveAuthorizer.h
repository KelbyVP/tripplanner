#pragma once

#include <QString>

#include <functional>

class DriveUploadTransport;

// Play Services consent and the Android VIEW intent. Desktop does not call
// these. The empty builds keep the sign-in file free of the JNI block.
void installAndroidDriveAuthorizer(DriveUploadTransport *transport);
void requestAndroidDriveAccess(const std::function<void(const QString &)> &done);
bool openAndroidConsentPage(const QString &url);
