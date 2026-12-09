#pragma once

#include <QByteArray>
#include <QString>

class AssetLogin;

/// Adopt a 200 password-grant body and settle `login.gate`.
/// CatalogRemote and TravelItemsRemote share this path. Each caller settles
/// a non-200 reply itself, because those two rules are not the same.
void settlePasswordGrant(AssetLogin &login, const QString &email, const QByteArray &body);
