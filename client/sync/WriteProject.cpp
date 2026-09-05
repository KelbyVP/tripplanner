#include "sync/WriteProject.h"

#include <cmath>
#include <limits>

namespace WriteProject {

namespace {

const QLatin1String kId("id");
const QLatin1String kRev("rev");

} // namespace

std::optional<int> readRev(const QJsonObject &row)
{
    const QJsonValue raw = row.value(kRev);
    // isDouble() is false for a missing key, a null, a string and a bool, which
    // is every way the wire can fail to carry a number.
    if (!raw.isDouble())
        return std::nullopt;
    const double value = raw.toDouble();
    // Every test below is made on the double, and the cast is reached only by a
    // value already known to be a whole number in range.
    //
    // NaN is why the order matters. It compares false against every bound, so
    // an order that narrows first and checks integrality afterwards hands
    // `static_cast<int>` a NaN - undefined behaviour, whatever answer happens to
    // fall out of it on this compiler. `isfinite` names it here instead, and
    // takes both infinities with it.
    //
    // The library's envelope carries `base_rev` as an int, so a value this
    // build could not put on the wire is no rev at all rather than a truncated
    // one. A truncated rev would name some other row's revision.
    const bool isARev = std::isfinite(value) && value >= 0.0
        && value <= static_cast<double>(std::numeric_limits<int>::max())
        && value == std::floor(value);
    if (!isARev)
        return std::nullopt;
    return static_cast<int>(value);
}

FieldWrite writeFor(const QString &collection,
                    const QJsonObject &row,
                    const QString &field,
                    const QJsonValue &value)
{
    FieldWrite write;
    write.collection = collection;
    write.uuid = row.value(kId).toString();
    write.field = field;
    write.value = value;
    write.baseRev = readRev(row);
    if (field.isEmpty())
        return write;

    // A field the row does not carry has no base, and Null is how JSON says
    // that. Undefined is not: `kvp::sync::ToJson` inserts the base into an
    // object, and inserting Undefined REMOVES the key, so a write that stated
    // "there was nothing here" would reach the server as one that stated
    // nothing at all - and 6.9 merges on exactly that value.
    const QJsonValue base = row.value(field);
    write.base = base.isUndefined() ? QJsonValue(QJsonValue::Null) : base;
    return write;
}

} // namespace WriteProject
