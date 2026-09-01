#pragma once

#include "AssetDescriptor.h"

/// Brief 17 K1. The `packing_plans` descriptor, run by the one AssetChannel
/// class. There is no PackingChannel: everything the packing path needs is a
/// value on AssetPackOps, so the five older descriptors keep a null pack slot
/// and stay inert.
extern const AssetDescriptor kPackingDescriptor;
