#pragma once

#include "faces/FaceModelSpec.h"

/// A score at the floor is a face. Below it is not.
bool yunetScoreKeeps(float score);

/// IoU above the floor suppresses the lower box. Equal does not.
bool yunetNmsSuppresses(float iou);
