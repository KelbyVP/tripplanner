#pragma once

#include "IClock.h"
#include "GroupLine.h"
#include "LeaveByCache.h"
#include "LeaveByEngine.h"
#include "LeaveByNotifier.h"
#include "platform/INotifierPlatform.h"

#include <cstddef>

#include <QAbstractListModel>
#include <QColor>
#include <QDateTime>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVector>

class ITripRepository;

/// One Leave-by group row after the ViewModel derives `behind`.
struct GroupRowView {
    QString line;
    bool behind{false};
    QColor dotColor;
};

/// Typed group list owned by Leave-by. `behind` is already derived.
class GroupRowModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Role {
        LineRole = Qt::UserRole + 1,
        BehindRole,
        DotColorRole
    };

    explicit GroupRowModel(QObject *parent = nullptr);

    void setRows(const QVector<GroupRowView> &rows);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    QVector<GroupRowView> m_rows;
};

/// app-spec 6.2's subtraction column, as a list model.
///
/// Same shape as GroupRowModel above, and deliberately not the same class: the
/// two role tables are genuinely different data, and merging them would mean a
/// row of QVariantMaps that no compiler checks. The one part that was not
/// different - the index guard both `data()` bodies open with - is a single
/// shared free function, so there is no copied body here.
class SubtractionRowModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Role {
        LabelRole = Qt::UserRole + 1,
        MinutesRole,
        TextRole
    };

    explicit SubtractionRowModel(QObject *parent = nullptr);

    void setRows(const QVector<SubtractionRow> &rows);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    QVector<SubtractionRow> m_rows;
};

/// What the Leave-by screen shows, including the ok / warn / alert ladder.
///
/// Brief 13 K2. This is a painter, not a second engine: it fills LeaveByInputs
/// from ITripRepository and the shipped walk pack, calls computeLeaveBy once,
/// and binds the snapshot. It holds no threshold of its own (the ladder is
/// ladderOf, in the engine header), no channel, no cache, and no file - the pack
/// is read once by LeaveByWalkPack::shipped(), in Domain.
///
/// It does own a one-second tick. tdd-01 6.4.7 permits that, as amended by this
/// brief, because the clock behind it is injectable and is read in exactly one
/// place: nowUtc() and nowLocal() below.
///
/// It also owns a LeaveByCache, which is the second amendment that same section
/// carries (Brief 13 PR 5). The rule's file clause guards against a ViewModel
/// that decides for itself what to open; this one decides nothing. The root is
/// injected by setCacheRoot, an empty root does no I/O at all, and every write
/// goes through one store with one shape.
///
/// Brief 14 amends the environment clause of that same section, and only that
/// clause. This class reads one variable, TP_URL, in one place, to answer one
/// question K11 makes a paint decision: is this build pointed at a server, in
/// which case the authored group names are a mockup standing in for people who
/// have not shared. TodayViewModel already reads the same name for the same
/// question, so answering it anywhere else would create a second authority on
/// it. No channel type is named in this header, no transport is linked, and the
/// group feed arrives as a plain {listed, raw rows} value.
class LeaveByViewModel : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(LeaveBy)
    QML_SINGLETON

    Q_PROPERTY(QString leaveBy READ leaveBy NOTIFY fixtureChanged)
    Q_PROPERTY(bool hasLeaveBy READ hasLeaveBy NOTIFY fixtureChanged)
    Q_PROPERTY(QString leaveByMeta READ leaveByMeta NOTIFY fixtureChanged)
    Q_PROPERTY(QString locationTitle READ locationTitle NOTIFY fixtureChanged)
    Q_PROPERTY(QString locationMeta READ locationMeta NOTIFY fixtureChanged)
    Q_PROPERTY(QString slackLine READ slackLine NOTIFY fixtureChanged)
    Q_PROPERTY(QString positionLabel READ positionLabel NOTIFY fixtureChanged)
    Q_PROPERTY(bool hasPosition READ hasPosition NOTIFY fixtureChanged)
    Q_PROPERTY(QString groupTitle READ groupTitle NOTIFY fixtureChanged)
    Q_PROPERTY(double journeyProgress READ journeyProgress NOTIFY fixtureChanged)
    Q_PROPERTY(QAbstractItemModel *groupRows READ groupRows NOTIFY fixtureChanged)
    Q_PROPERTY(QString fixtureBanner READ fixtureBanner NOTIFY fixtureChanged)

    // Brief 14 K17. Whether the card exists at all. An empty group is not a
    // heading over blank space - that reads as a failure - so the screen binds
    // this and the whole card goes away.
    Q_PROPERTY(bool hasGroup READ hasGroup NOTIFY fixtureChanged)
    // K17, K22. Four slots, frozen copy, nine words. They are constants rather
    // than QML literals for the same reason subtractionLabel is: the word gate
    // counts literals, and these are chrome the gate has to know by name.
    Q_PROPERTY(QString shareHeadingBackLabel READ shareHeadingBackLabel CONSTANT)
    Q_PROPERTY(QString shareAtPierLabel READ shareAtPierLabel CONSTANT)
    Q_PROPERTY(QString shareStillOutLabel READ shareStillOutLabel CONSTANT)
    Q_PROPERTY(QString shareStopLabel READ shareStopLabel CONSTANT)
    Q_PROPERTY(QStringList checkinVerbs READ checkinVerbs CONSTANT)
    // K25. A tap never does nothing. Silent at rest, so it costs no at-rest
    // word; it carries its own signal because a refusal moves nothing else.
    Q_PROPERTY(QString shareRefusalLine READ shareRefusalLine NOTIFY shareRefusalLineChanged)

    // PR 6. The working behind the numeral, why there is none, what to do about
    // it, the agent to call, and app-spec 5.2's sync strip - one composition,
    // shared with Today.
    Q_PROPERTY(QString unavailableReason READ unavailableReason NOTIFY fixtureChanged)
    Q_PROPERTY(QString primaryAction READ primaryAction NOTIFY fixtureChanged)
    Q_PROPERTY(QString portAgent READ portAgent NOTIFY fixtureChanged)
    Q_PROPERTY(QString syncChip READ syncChip NOTIFY fixtureChanged)
    Q_PROPERTY(QString subtractionLabel READ subtractionLabel CONSTANT)
    // PR 7a, K18. Whether a local alarm is standing. A denied permission is a
    // painted state, not a log line: a traveller who believes an alarm will
    // fire, and gets none, is worse off than one who never expected it.
    Q_PROPERTY(QString alarmState READ alarmState NOTIFY fixtureChanged)
    Q_PROPERTY(bool alarmPermissionDenied READ alarmPermissionDenied NOTIFY fixtureChanged)
    Q_PROPERTY(QAbstractItemModel *subtractionRows READ subtractionRows NOTIFY fixtureChanged)

    // K8. The clock moves once a second and the rest of the screen does not, so
    // it carries its own signal: a tick must not repaint the page. The phone
    // clock at the foot moves on the same beat, so it rides the same signal.
    Q_PROPERTY(QString clockLine READ clockLine NOTIFY clockLineChanged)
    Q_PROPERTY(QString deviceClockLine READ deviceClockLine NOTIFY clockLineChanged)

    Q_PROPERTY(QString liveLine READ liveLine CONSTANT)
    Q_PROPERTY(QString pageTitle READ pageTitle CONSTANT)
    Q_PROPERTY(QString leaveByLabel READ leaveByLabel CONSTANT)
    Q_PROPERTY(QString standbyTitle READ standbyTitle CONSTANT)
    Q_PROPERTY(QString standbyMeta READ standbyMeta CONSTANT)
    Q_PROPERTY(QString backLabel READ backLabel CONSTANT)

    Q_PROPERTY(int slackMinutes READ slackMinutes NOTIFY slackMinutesChanged)
    Q_PROPERTY(QColor borderColor READ borderColor NOTIFY borderColorChanged)

public:
    // No default argument on purpose: Qt picks the default constructor over
    // create() when one exists, and this singleton must be built by create().
    explicit LeaveByViewModel(QObject *parent);

    /// Builds the QML singleton and wires it to the process fixture repository.
    static LeaveByViewModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    /// Brief 14 K26. The one repository is owned elsewhere, so create() offers
    /// itself to a hook the app sets and takes back whatever that hook decides.
    /// A plain function pointer, deliberately: it names no channel and no
    /// session, so this class stays off the network module.
    using CreateAttach = void (*)(LeaveByViewModel *);
    static void setCreateAttach(CreateAttach fn);

    void setTripRepository(ITripRepository *repo);

    /// K4. Where last-good leave-by snapshots live. create() passes
    /// AppDataLocation + "/leaveby"; tests pass a temp path; a ViewModel that
    /// is never given one writes and reads nothing.
    void setCacheRoot(const QString &root);

    /// K18, K19, PR 7b. The operating system's alarm surface. Every ViewModel
    /// starts on the desktop no-op, so a build with no Android platform is
    /// silent rather than undefined; the Android implementation replaces it
    /// here when it lands, and tests substitute a counting double.
    void setNotifierPlatform(INotifierPlatform *platform);
    /// C++ test API. The seam is a pointer identity, so the cross-attach cases
    /// have to be able to read it.
    ITripRepository *tripRepository() const { return m_repo; }

    QString leaveBy() const;
    bool hasLeaveBy() const;
    QString leaveByMeta() const;
    QString clockLine() const;
    QString locationTitle() const;
    QString locationMeta() const;
    QString slackLine() const;
    QString positionLabel() const;
    bool hasPosition() const;
    QString groupTitle() const;
    double journeyProgress() const;
    QAbstractItemModel *groupRows() const;
    QString fixtureBanner() const;
    QString liveLine() const;
    QString pageTitle() const;
    QString leaveByLabel() const;
    QString standbyTitle() const;
    QString standbyMeta() const;
    QString backLabel() const;

    bool hasGroup() const;
    QString shareHeadingBackLabel() const;
    QString shareAtPierLabel() const;
    QString shareStillOutLabel() const;
    QString shareStopLabel() const;
    QStringList checkinVerbs() const;
    QString shareRefusalLine() const;

    /// K25's whole table, in K11's order of appearance, so one test can read
    /// all five and no caller can invent a sixth wording.
    static QStringList shareRefusalLines();

    /// K17, K25. The tap. It goes to the repository - the one seam this class
    /// depends on - which owns the actor gate, the ids and the pending create.
    /// A repository with no channel behind it refuses, out loud: a control that
    /// appeared to have sent is worse than one that says it did not.
    Q_INVOKABLE void shareStatus(const QString &status);

    /// Brief 14 K11, K23. The group feed, as a value. Whoever holds a channel
    /// hands the rows over; this class never asks for them, which is what keeps
    /// the transport out of the painter. The repository pushes the live feed
    /// through here too, so there is one way in and not two.
    void setGroupFeed(const GroupFeed &feed);
    /// K13. Which author is the reader. Empty means nobody, and the card names
    /// everyone it can name.
    void setSelfUserId(const QString &userId);

    int slackMinutes() const;
    QColor borderColor() const;

    QString unavailableReason() const;
    QString primaryAction() const;
    QString deviceClockLine() const;
    QString portAgent() const;
    /// C4. Composed by SyncChip, exactly as Today composes it. This class holds
    /// no glyph and no rule of its own.
    QString syncChip() const;
    /// The disclosure affordance. A getter rather than a QML literal because
    /// CHROME_BUDGET measures 23 of 23: one `text: "..."` fails the gate at 24.
    QString subtractionLabel() const;
    QString alarmState() const;
    bool alarmPermissionDenied() const;
    QAbstractItemModel *subtractionRows() const;

    /// K12, K13. Device-local terms of the formula. They default to the pack's
    /// own default_buffer_min and to walking; persistence lands in the brief
    /// that gives the user a control to set them.
    void setBufferMinutes(int minutes);
    void setMode(const QString &mode);

    /// C++ test API. Not QML.
    QString borderState() const;
    int demoOffsetMinutes() const { return m_demoOffsetMinutes; }
    void setDemoOffsetMinutes(int minutes);
    void setDemoState(const QString &state);

    /// Copies both instants from `clock` and recomputes. `nullptr` returns the
    /// reads to `systemClock()`.
    void setClock(const IClock &clock);
    void setClock(std::nullptr_t);

signals:
    void fixtureChanged();
    void clockLineChanged();
    void shareRefusalLineChanged();

    void slackMinutesChanged();
    void borderStateChanged();
    void borderColorChanged();
    void demoOffsetMinutesChanged();

private:
    QDateTime nowUtc() const;
    QDateTime nowLocal() const;
    /// One paint, and the cache traffic that goes with it: a good answer is
    /// remembered, a day the repository cannot answer for is repainted from
    /// what was remembered. Not const, because both of those write.
    LeaveBySnapshot compute();
    /// K4, K21, K29. Fixture rows are authored data, a demo shift is a lever,
    /// and a look-locked frame is a mockup. None of the three is an observation
    /// worth remembering, and none may come back later dressed as last-good.
    bool cacheEligible() const;
    /// K21, K29. A demo shift is a lever and a look-locked frame is a mockup;
    /// neither may set an alarm on a traveller's phone. There is no source
    /// clause here on purpose: the fixture path is already silent because its
    /// slack is not live, and blocking it by source would make a real ship-day
    /// run of --page leaveby untestable.
    bool noticesEligible() const;
    /// The tick's path: recompute and emit only what actually moved.
    void recompute();
    void updateTick();
    int effectiveSlack() const;
    void notifyAlertProperties();
    void notifyAll();
    void refreshGroupRows();

    /// K11's one environment read, in one place. See the class comment.
    bool configuredForAServer() const;
    void setRefusal(const QString &line);
    /// Brief 14 K15. Takes the live feed off the one seam, if the repository
    /// has one. A repository with no group channel leaves whatever was handed
    /// over directly alone, which is what keeps rung 2 testable without one.
    void pullGroupFeed();
    /// K25's table, read off the repository rather than decided here: this
    /// class knows the wordings, and the repository knows what happened.
    void applyShareOutcome(const QString &outcome);

    ITripRepository *m_repo{nullptr};
    GroupRowModel m_groupRows;
    /// K11's rung 1. A feed that was never handed over is not a feed that came
    /// back empty, so "was setGroupFeed ever called" is its own fact.
    bool m_hasFeed{false};
    GroupFeed m_feed;
    QString m_selfUserId;
    QString m_shareRefusal;
    SubtractionRowModel m_subRows;
    QTimer m_tick;
    LeaveByCache m_cache;
    /// K26. The alarms, and the record of which of them are already set. Its
    /// root is the cache's, so the fired record sits beside the snapshot it
    /// belongs to and one setter names one directory.
    LeaveByNotifier m_notifier;
    /// F3.2's reader. The tick recomputes once a second, so without this the
    /// last-good file would be rewritten every second for an answer that did
    /// not move. This is why the engine hashes its inputs at all.
    QString m_lastWrittenHash;
    LeaveBySnapshot m_snapshot;
    int m_bufferMin{0};
    QString m_mode{QStringLiteral("walk")};
    int m_demoOffsetMinutes{0};
    bool m_demoActive{false};
    QDateTime m_testUtc;
    QDateTime m_testLocal;
    bool m_clocksInjected{false};
};
