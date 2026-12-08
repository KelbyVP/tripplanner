#pragma once

#include <QQmlEngine>

/// A QML singleton callback that builds a new object on every call.
/// Today and Leave-by use this. A cached instance would hand a second
/// engine the session the first engine already destroyed.
template <typename T>
T *qmlFreshInstance(QQmlEngine *engine)
{
    auto *instance = new T(engine);
    if (engine)
        QQmlEngine::setObjectOwnership(instance, QQmlEngine::CppOwnership);
    return instance;
}

/// A QML singleton callback that returns one C++-owned instance.
/// `make` runs once. Ownership is set on every call so a later engine
/// cannot collect the object the first engine saw.
template <typename T, typename Make>
T *qmlSingleton(QQmlEngine *, Make make)
{
    static T *instance = nullptr;
    if (!instance)
        instance = make();
    QQmlEngine::setObjectOwnership(instance, QQmlEngine::CppOwnership);
    return instance;
}
