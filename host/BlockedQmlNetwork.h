#pragma once

class QQmlEngine;

/// QML http/https never leave the device. Header stays off Qt Network.
void installBlockedQmlNetwork(QQmlEngine *engine);
