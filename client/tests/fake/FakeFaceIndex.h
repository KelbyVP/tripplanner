#pragma once

#include "faces/FaceIndex.h"

class FakeFaceIndex : public FaceIndex
{
public:
    explicit FakeFaceIndex(const QString &root, const QString &scope = QStringLiteral("s1"))
        : FaceIndex(root, scope)
    {
    }
};
