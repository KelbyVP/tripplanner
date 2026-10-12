#pragma once

#include <QAbstractListModel>
#include <QColor>
#include <QDate>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QTimer>
#include <QVector>

#include "TripData.h"

class AssetChannel;
class AssetChannelSignals;
class DayEventStore;
class ITripRepository;
struct DayRow;

/// Typed occasion list owned by Today. QML and the detail getters share it.
class OccasionModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Role {
        TimeRole = Qt::UserRole + 1,
        ClockRole,
        MeridiemRole,
        NameRole,
        NoteRole,
        EyebrowRole,
        DetailRole,
        CriticalRole,
        TimeColorRole,
        NameColorRole,
        MeridiemColorRole
    };

    explicit OccasionModel(QObject *parent = nullptr);

    void setRows(const QVector<Occasion> &rows);
    void refreshColors();
    const Occasion *at(int row) const;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    QVector<Occasion> m_rows;
};

/// What the Today screen shows. C++ properties only - no Qt UI types (K7).
class TodayViewModel : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Today)
    QML_SINGLETON

    Q_PROPERTY(QString dateLabel READ dateLabel NOTIFY dateLabelChanged)
    Q_PROPERTY(QString currentDateIso READ currentDateIso NOTIFY journalChanged)
    Q_PROPERTY(QString fixtureBanner READ fixtureBanner NOTIFY fixtureChanged)
    Q_PROPERTY(QString syncChip READ syncChip NOTIFY syncChanged)
    Q_PROPERTY(QString journalLine READ journalLine NOTIFY journalChanged)
    Q_PROPERTY(QString stampPlace READ stampPlace NOTIFY journalChanged)
    Q_PROPERTY(QString stampRegion READ stampRegion NOTIFY journalChanged)
    Q_PROPERTY(QString stampDate READ stampDate NOTIFY journalChanged)
    Q_PROPERTY(QString postcardCaption READ postcardCaption NOTIFY journalChanged)
    Q_PROPERTY(QString heroSource READ heroSource NOTIFY journalChanged)
    Q_PROPERTY(QString artworkState READ artworkState NOTIFY artworkStateChanged)
    Q_PROPERTY(QString ashoreRange READ ashoreRange NOTIFY journalChanged)
    Q_PROPERTY(bool hasAshoreRange READ hasAshoreRange NOTIFY journalChanged)
    /// Brief 23 K4. True on a land day, so the ashore emergency chip can bind
    /// visibility to it. Sea days are false.
    Q_PROPERTY(bool isLandDay READ isLandDay NOTIFY journalChanged)
    /// The visible day's port name, for a sheet opened pre-targeted to today's
    /// port call (Brief 23 K4). Not a land-day test by itself - a sea day
    /// usually carries no port name, but the crossing label is a name too;
    /// pair it with isLandDay before opening anything.
    Q_PROPERTY(QString portName READ portName NOTIFY journalChanged)
    /// Brief 23 K4. The ashore chip's fixed label. Land-day chrome: silent at
    /// rest on sea days and in the repository-less harness, so it spends no
    /// budget word and word_budget_check.py lists the bind instead.
    Q_PROPERTY(QString portInfoLabel READ portInfoLabel CONSTANT)
    Q_PROPERTY(QAbstractItemModel *occasions READ occasions NOTIFY occasionsChanged)
    Q_PROPERTY(int selectedOccasion READ selectedOccasion WRITE setSelectedOccasion
                   NOTIFY selectedOccasionChanged)
    Q_PROPERTY(QString detailTime READ detailTime NOTIFY detailChanged)
    Q_PROPERTY(QString detailName READ detailName NOTIFY detailChanged)
    Q_PROPERTY(QString detailBody READ detailBody NOTIFY detailChanged)
    Q_PROPERTY(QString detailHeroSource READ detailHeroSource NOTIFY detailChanged)
    Q_PROPERTY(QString closeLabel READ closeLabel CONSTANT)
    Q_PROPERTY(QString addEventLabel READ addEventLabel CONSTANT)
    Q_PROPERTY(QString saveEventLabel READ saveEventLabel CONSTANT)
    Q_PROPERTY(QString eventTimePlaceholder READ eventTimePlaceholder CONSTANT)
    Q_PROPERTY(QString eventTitlePlaceholder READ eventTitlePlaceholder CONSTANT)
    Q_PROPERTY(QString eventNotePlaceholder READ eventNotePlaceholder CONSTANT)
    Q_PROPERTY(bool canGoPrev READ canGoPrev NOTIFY journalChanged)
    Q_PROPERTY(bool canGoNext READ canGoNext NOTIFY journalChanged)
    Q_PROPERTY(bool isLiveDay READ isLiveDay NOTIFY journalChanged)

public:
    // No default argument on purpose: Qt picks the default constructor over
    // create() when one exists, and this singleton must be built by create().
    explicit TodayViewModel(QObject *parent);

    /// Builds the QML singleton and wires it to the process fixture repository.
    static TodayViewModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    using CreateAttach = void (*)(TodayViewModel *);
    static void setCreateAttach(CreateAttach fn);

    void setTripRepository(ITripRepository *repo);
    ITripRepository *tripRepository() const { return m_repo; }

    /// Non-owning. Tests pass FakeArtworkTransport + AssetChannel.
    void setArtworkChannel(AssetChannel *channel);
    /// Non-owning. Tests pass FakeArtworkTransport + AssetChannel.
    void setCaptionChannel(AssetChannel *channel);
    /// Test seam or TP_URL override. Empty leaves the channel idle.
    void setBaseUrl(const QString &url);

    /// Test seam: inject a local cache file URL. Empty clears the override.
    void setCacheFileUrl(const QString &url);
    QString artworkState() const;
    void setArtworkState(const QString &state);

    /// Non-owning. Traveler-authored day events (TP-15), Scope A only (TP-16).
    void setDayEventStore(DayEventStore *store);
    DayEventStore *dayEventStore() const { return m_dayEvents; }

    QString dateLabel() const;
    QString currentDateIso() const;
    QString fixtureBanner() const;
    /// app-spec 5.2 chip. Empty while the day is live, idle, or still checking;
    /// a glyph once the repository is serving rows it could not refresh (K5).
    QString syncChip() const;
    QString journalLine() const;
    QString stampPlace() const;
    QString stampRegion() const;
    QString stampDate() const;
    QString postcardCaption() const;
    QString heroSource() const;
    QString ashoreRange() const;
    bool hasAshoreRange() const;
    bool isLandDay() const;
    QString portName() const;

    QAbstractItemModel *occasions() const;
    int selectedOccasion() const { return m_selectedOccasion; }
    void setSelectedOccasion(int index);
    QString detailTime() const;
    QString detailName() const;
    QString detailBody() const;
    QString detailHeroSource() const;
    QString closeLabel() const;
    QString addEventLabel() const { return QStringLiteral("Add event"); }
    // Brief 23 K4. Glyph first, written as a code point so this header stays
    // ASCII and no compiler codepage guess can change what is painted.
    QString portInfoLabel() const
    {
        return QString(QChar(0x26D1)) + QLatin1String(" Port info");
    }
    QString saveEventLabel() const { return QStringLiteral("Save"); }
    QString eventTimePlaceholder() const { return QStringLiteral("HH:mm"); }
    QString eventTitlePlaceholder() const { return QStringLiteral("Title"); }
    QString eventNotePlaceholder() const { return QStringLiteral("Note"); }

    /// TP-15. Traveler diary write. Empty day stays empty until this is called.
    /// Scope is always trip Scope A (TP-16) — no share-some UI.
    Q_INVOKABLE QString addEvent(const QString &startHhmm, const QString &name,
                                 const QString &note = QString());
    Q_INVOKABLE void removeEvent(const QString &id);

    Q_INVOKABLE void selectPrevDay();
    Q_INVOKABLE void selectNextDay();
    Q_INVOKABLE void selectLiveDay();
    Q_INVOKABLE void selectDate(const QDate &date);
    Q_INVOKABLE void restoreLastDate();
    bool canGoPrev() const;
    bool canGoNext() const;
    bool isLiveDay() const;

signals:
    void dateLabelChanged();
    void fixtureChanged();
    void journalChanged();
    void occasionsChanged();
    void selectedOccasionChanged();
    void detailChanged();
    void artworkStateChanged();
    void syncChanged();

private slots:
    void onPollTimeout();
    void onArtworkChannelChanged();
    void onCaptionChannelChanged();

private:
    void notifyAll();
    /// Brief 11 K13 and K22. The whole diary repaint: take the rows the
    /// repository already resolved, decide which row stays open, and tell QML.
    /// It performs no I/O, starts no timer and asks the repository for nothing
    /// but its answer - the request, the 60 s re-list and the prefetch walk all
    /// live behind ITripRepository (K23, K24).
    void paintDiary();
    void maybeEnsurePostcard();
    void maybeEnsureCaption();
    void maybeEnsureSelectedOccasion();
    /// Walks every other day once. The caller must hold a channel and a
    /// repository; maybeEnsurePostcard() is the one caller and it gates on both.
    void prefetchOtherDays();
    /// Names the calendar the prefetch walked, so a new list re-walks and the
    /// same list does not.
    QString dayListSignature() const;
    void syncPollTimer();
    /// The repository's answer for the visible day, or null when it has none.
    const DayRow *visibleDayRow() const;
    /// That day's port name. The hero memory and heroSource key on it (K27).
    QString visiblePortName() const;
    void rememberVisibleHero();
    void logTodayHero();
    QString effectiveBaseUrl() const;

    ITripRepository *m_repo{nullptr};
    DayEventStore *m_dayEvents{nullptr};
    AssetChannel *m_channel{nullptr};
    AssetChannelSignals *m_channelSignals{nullptr};
    AssetChannel *m_captions{nullptr};
    AssetChannelSignals *m_captionSignals{nullptr};
    QTimer m_pollTimer;
    OccasionModel m_occasions;
    int m_selectedOccasion{-1};
    QString m_cacheFileUrl;
    QString m_visibleHeroUrl;
    QString m_visibleHeroPort;
    QString m_baseUrl;
    QString m_artworkState{QStringLiteral("idle")};
    QString m_prefetchedSignature;
    /// The date the diary last painted. K22 reads it to tell a same-day refresh
    /// (keep the open row) from a day flip (close the sheet).
    QDate m_paintedDate;
};
