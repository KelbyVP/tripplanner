#pragma once

#include "AssetDescriptor.h"

/// Brief 11 K2. The diary is a DESCRIPTOR VALUE that AssetChannel runs, not an
/// OccasionChannel class: the endpoint, the pure mapper and the interim store
/// are the four function pointers of AssetOccasionOps, and the channel learns
/// nothing about occasions from carrying them.
///
/// K1 keeps it read-only. There is no create, no enqueue and no worker; the
/// seed on the server is the whole source, and the client only lists it.
extern const AssetDescriptor kOccasionDescriptor;
