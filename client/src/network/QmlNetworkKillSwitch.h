#pragma once

class QQmlEngine;

/// Install before the first QML load. Every QML request then fails.
void tpInstallQmlNetworkKillSwitch(QQmlEngine *engine);
