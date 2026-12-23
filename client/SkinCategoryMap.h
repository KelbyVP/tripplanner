#pragma once

#include "SkinOverrideStore.h"

#include <QHash>
#include <QString>
#include <QVector>

#include <optional>

/// app-spec §2.7's proposal table, as a device-local settings map.
///
/// One row of the §2.7 proposal table is one category: three signals (light,
/// time, place) and the skin a later proposer would set for it. The eight
/// rows are the whole table — no invented occasions. Rows 3 and 4 propose
/// none today; row 8 is the leave-by rule, the one category §2.7 rule 5 lets
/// the app apply without asking.
///
/// This class is the table and the user's override of it, not a proposer.
/// Nothing here changes the running skin: SkinController keeps Ctrl+T,
/// QSettings `skin/id`, and the look-lock path, and its "No automatic
/// proposals (K14)" comment stays true. K14 holds — no sensor, no place
/// detection, no banner: resolve() reads the three signal values it is
/// handed and nothing else.
///
/// The override file is `<store root>/skin/category-map.json`. SkinOverrideStore
/// writes it through JsonFileStore (tmp then rename, scratch recovered on read). It is
/// device-local and does not sync: a skin describes where a device is, not
/// who a user is. An empty root does no I/O — the table defaults live in
/// memory and no file is read or written (TDD 01 §6.4.7's second amendment).
/// On read, an unknown category id or an unknown skin id is dropped and that
/// row falls back to its table default; a corrupt file is a miss, never a
/// crash.
class SkinCategoryMap
{
public:
    /// The three §2.7 signals. Values are the table's own; there is no other
    /// vocabulary and no reading of a device from here.
    enum class Light { Sun, Bright, Indoor, Dark };
    enum class Time { Day, Dusk, Night };
    enum class Place { InTransit, AtPlace, Unknown };

    /// One row of the proposal table, in table order. `defaultSkinId` empty
    /// is the table's None: the row is shown, and it proposes nothing.
    /// `times` empty is any time; `place` nullopt is any place;
    /// `leaveByScreen` marks row 8, which matches on the leave-by screen
    /// being open with light Sun and never on a Time or a Place.
    struct Row
    {
        QString id;
        QString label;
        QString defaultSkinId;
        Light light{Light::Sun};
        QVector<Time> times;
        std::optional<Place> place;
        bool leaveByScreen{false};
    };

    /// The eight rows, in §2.7 table order. Normative; labels are the chip
    /// words the settings screen paints.
    static const QVector<Row> &rows();

    /// Tests pass a temp path. Production passes AppDataLocation, and the
    /// file lands at `<root>/skin/category-map.json`. An empty root is a map
    /// that never reads and never writes.
    explicit SkinCategoryMap(const QString &storeRoot);

    /// Points the map at another root and loads it. Keeps one object where a
    /// caller holds it by value.
    void setStoreRoot(const QString &storeRoot);

    /// `<root>/skin/category-map.json`, absolute. Empty for an empty root,
    /// so no caller can be handed a path that names no file.
    QString filePath() const;

    /// The effective skin of one category: the stored override when there is
    /// one, else the table default. Empty for a row that proposes none.
    QString skinFor(const QString &categoryId) const;

    /// Stores the user's choice for one category and writes the file. An
    /// empty skinId is the row's None. False on a category the table does not
    /// have or a skin id that is neither empty nor a catalogue id — the map
    /// never stores a skin the catalogue does not ship. An empty root keeps
    /// the choice in memory and writes nothing.
    bool setCategorySkin(const QString &categoryId, const QString &skinId);

    /// Drops every override: the table defaults again, written through.
    void reset();

    /// The pure resolution the later proposer reads. Row 8 first: with the
    /// leave-by screen open and light Sun, its skin applies at once,
    /// whatever Time and Place are, ahead of any other row's override
    /// (§2.7 rule 5). Otherwise the first row whose signals match answers.
    /// No sensor read and no network call — the parameters are the only
    /// input, so the signature is the proof.
    QString resolve(Light light, Time time, Place place, bool leaveByOpen) const;

    struct AutoProposal
    {
        QString skinId;
        QString categoryId;
        bool applyImmediately{false};
    };

    /// Evaluates the §2.7 proposal table with the user's automatic-proposal
    /// toggle: row 8 (`leaveByOpen && light == Sun`) applies immediately
    /// regardless of toggle (§2.7 rule 5); other rows propose only when
    /// `autoProposalsEnabled` is true.
    AutoProposal evaluateAutoProposal(Light light, Time time, Place place,
                                      bool leaveByOpen,
                                      bool autoProposalsEnabled) const;

private:
    void load();
    bool writeOverrides() const;

    SkinOverrideStore m_store;
    QHash<QString, QString> m_overrides;
};
