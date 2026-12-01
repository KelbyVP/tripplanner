#include "faces/YunetDecode.h"

bool yunetScoreKeeps(float score)
{
    return score >= kYunetScoreFloor;
}

bool yunetNmsSuppresses(float iou)
{
    return iou > kYunetNmsIou;
}
