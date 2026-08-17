#pragma once

#include <QQmlNetworkAccessManagerFactory>

#include <memory>

class QQmlEngine;

/// Qt 6.11 does not take ownership of the factory. Keep this until after the engine dies.
using TpQmlKillSwitch = std::unique_ptr<QQmlNetworkAccessManagerFactory>;

/// Install before the first QML load. Every QML request then fails.
/// Caller owns the factory and must keep it until after the engine dies.
QQmlNetworkAccessManagerFactory *tpInstallQmlNetworkKillSwitch(QQmlEngine *engine);
