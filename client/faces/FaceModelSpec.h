#pragma once

/// YuNet / SFace sizes shared by the desktop backend and the device probe.
constexpr float kYunetScoreFloor = 0.6f;
constexpr float kYunetNmsIou = 0.3f;
constexpr int kYunetInput = 320;
constexpr int kSfaceEdge = 112;
constexpr int kSfaceDim = 128;
constexpr float kSfaceCosineFloor = 0.363f;
