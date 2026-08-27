#pragma once

#include <QMetaObject>
#include <QMetaProperty>
#include <QObject>
#include <QVariant>

// Reads every declared Q_PROPERTY of an object once.
//
// A ViewModel getter is trivial but it is still a seam: QML reads it, so a
// getter that throws or dereferences a null fixture breaks the screen. One
// sweep exercises every getter, so a new property cannot ship unread.
inline void tpSweepProperties(const QObject *object)
{
    const QMetaObject *meta = object->metaObject();
    for (int i = 0; i < meta->propertyCount(); ++i) {
        const QMetaProperty property = meta->property(i);
        if (property.isReadable())
            (void)property.read(object);
    }
}
