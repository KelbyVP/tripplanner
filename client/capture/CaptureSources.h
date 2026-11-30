#pragma once

#include "capture/CaptureIndex.h"
#include "capture/ClockSource.h"
#include "capture/LocationSource.h"
#include "capture/MediaSource.h"
#include "capture/StorageSource.h"

#include <QByteArray>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QString>
#include <QUuid>

#include <optional>

/// Brief 15 sensor / clock / location / storage seams.
/// The four ports live in their own headers. Fakes live in
/// client/tests/support/FakeCaptureSources.h.
