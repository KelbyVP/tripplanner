#include "LeaveByWalkPack.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QLatin1String>
#include <QtGlobal>

namespace {

/// The qrc path of the shipped manifest, named the way
/// artwork_manifest.json and captions_manifest.json are named.
///
/// The version used to live in the filename (walk_2026.08.1.json), which meant
/// a re-export either left the previous curation on disk beside the new one or
/// required this line and the RESOURCES entry to move in step with it. The
/// bundle version lives INSIDE the file instead (`bundle_version`), exactly as
/// the other two manifests carry theirs, so tools/export-walk-bundle.mjs
/// overwrites one path and nothing has to be renamed to ship a new curation.
const char *const kShippedPackPath =
    ":/qt/qml/TripPlanner/assets/leaveby/walk_manifest.json";

/// One rule for every duration in the pack: a whole, non-negative number of
/// minutes, or -1 for "not a duration". Absent, non-numeric, fractional and
/// negative all answer -1 on purpose - none of them is a number of minutes, and
/// the caller must not turn any of them into a zero-minute walk (K11).
int duration(const QJsonObject &object, const char *key)
{
    const QJsonValue value = object.value(QLatin1String(key));
    if (!value.isDouble())
        return -1;
    // A fractional value keeps the -1: half a minute of walking is a typo.
    return value.toInt(-1);
}

} // namespace

LeaveByWalkPack LeaveByWalkPack::parse(const QByteArray &json)
{
    LeaveByWalkPack pack;
    const QJsonDocument document = QJsonDocument::fromJson(json);
    if (!document.isObject())
        return pack; // unparseable, or a document that is not a pack
    const QJsonObject root = document.object();

    // A value that is not a duration reads as zero here rather than as a miss:
    // these three are trip-wide padding, and a pack with no contingency block
    // is still a usable pack. A port's own minutes are not treated this way.
    // Provenance. QJsonValue::toString answers an empty string for an absent
    // key and for a number, an array, an object, null and true alike, so a
    // pack that claims something that is not a string claims nothing - which
    // is the honest reading, and never a throw.
    pack.m_source = root.value(QLatin1String("source")).toString();

    const QJsonObject contingency = root.value(QLatin1String("contingency")).toObject();
    pack.m_contingencyWalkMin = qMax(0, duration(contingency, "walk"));
    pack.m_contingencyTaxiMin = qMax(0, duration(contingency, "taxi"));
    pack.m_defaultBufferMin = qMax(0, duration(root, "default_buffer_min"));

    const QJsonValue byPort = root.value(QLatin1String("by_port"));
    if (!byPort.isObject())
        return pack; // no port table is an empty pack, not a broken one
    const QJsonObject ports = byPort.toObject();
    for (auto it = ports.constBegin(); it != ports.constEnd(); ++it) {
        if (!it.value().isObject())
            continue;
        const QJsonObject row = it.value().toObject();
        const int walk = duration(row, "walk_min");
        const int taxi = duration(row, "taxi_min");
        // K11: never a partial hit. A missing taxi is not a free taxi, and a
        // dropped entry blanks the leave-by, which is the honest answer.
        if (walk < 0 || taxi < 0)
            continue;
        WalkPackEntry entry;
        entry.hit = true;
        entry.walkMin = walk;
        entry.taxiMin = taxi;
        entry.portAgent = row.value(QLatin1String("port_agent")).toString();
        // Empty on the placeholder, the provider's sentence on an exported
        // pack. Set only on an entry that already passed the K11 check above,
        // so a basis never travels with minutes that were dropped.
        entry.basis = row.value(QLatin1String("basis")).toString();
        pack.m_byPort.insert(it.key(), entry);
    }
    return pack;
}

LeaveByWalkPack LeaveByWalkPack::load(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return LeaveByWalkPack();
    return parse(file.readAll());
}

const LeaveByWalkPack &LeaveByWalkPack::shipped()
{
    // The qrc idiom FixtureTrip and Fonts already use. Parsed once because the
    // pack is immutable curated data; a per-caller parse would re-read the
    // resource on every paint of the leave-by screen.
    static const LeaveByWalkPack pack = load(QString::fromLatin1(kShippedPackPath));
    return pack;
}

WalkPackEntry LeaveByWalkPack::lookup(const QString &portName) const
{
    // The key is the server's days.place_name, verbatim. QHash::value returns a
    // default-constructed entry on a miss, and that default is hit=false with
    // all-zero minutes, so a miss cannot read as another port's numbers.
    return m_byPort.value(portName);
}
