#pragma once

#include "AssetDescriptor.h"

/// Brief 14 K15. The `checkins` descriptor, run by the one AssetChannel class.
/// There is no GroupChannel: everything the group path needs is a value on
/// AssetGroupOps, so the four older descriptors keep a null group slot and stay
/// inert.
extern const AssetDescriptor kCheckinDescriptor;
