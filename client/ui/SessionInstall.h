#pragma once

#include <QObject>

/// The one create-time hook. Each screen used to keep its own
/// `setCreateAttach` function pointer. Production arms this once;
/// a test arms it for that case and clears it after.
class SessionInstall
{
public:
    using Hook = void (*)(QObject *);

    static void arm(Hook hook) { slot() = hook; }
    static void clear() { slot() = nullptr; }
    static Hook hook() { return slot(); }

    static void fire(QObject *object)
    {
        if (slot() && object)
            slot()(object);
    }

private:
    static Hook &slot()
    {
        static Hook installed = nullptr;
        return installed;
    }
};
