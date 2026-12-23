#pragma once

#include <QAbstractListModel>
#include <QColor>
#include <QDate>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QStringList>
#include <QVector>

#include "ActiveDay.h"
#include "DayArtworkCoordinator.h"
#include "DiaryVM.h"

#include "TripData.h"

class AssetChannel;
class IPipelineLog;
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

public:
    enum SyncFault { NoSyncFault, OfflineSyncFault, FailedSyncFault };
    Q_ENUM(SyncFault)

    Q_PROPERTY(QString dateLabel READ dateLabel NOTIFY dateLabelChanged)
    Q_PROPERTY(QString currentDateIso READ currentDateIso NOTIFY journalChanged)
    Q_PROPERTY(QString fixtureBanner READ fixtureBanner NOTIFY fixtureChanged)
    Q_PROPERTY(QString syncChip READ syncChip NOTIFY syncChanged)
    Q_PROPERTY(SyncFault syncFault READ syncFault NOTIFY syncChanged)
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
    Q_PROPERTY(QString clockChangeAdvisory READ clockChangeAdvisory NOTIFY journalChanged)
    Q_PROPERTY(QString activeCategory READ activeCategory WRITE setActiveCategory
                   NOTIFY categoriesChanged)
    Q_PROPERTY(QStringList categoryChoices READ categoryChoices NOTIFY categoriesChanged)
    /// Look-lock is a launch mode. The diary chips read it so a plate stays put.
    Q_PROPERTY(bool lookLock READ lookLock NOTIFY categoriesChanged)
    Q_PROPERTY(QAbstractItemModel *occasions READ occasions NOTIFY occasionsChanged)
    Q_PROPERTY(int selectedOccasion READ selectedOccasion WRITE setSelectedOccasion
                   NOTIFY selectedOccasionChanged)
    Q_PROPERTY(QString detailTime READ detailTime NOTIFY detailChanged)
    Q_PROPERTY(QString detailName READ detailName NOTIFY detailChanged)
    Q_PROPERTY(QString detailBody READ detailBody NOTIFY detailChanged)
    Q_PROPERTY(QString detailHeroSource READ detailHeroSource NOTIFY detailChanged)
    Q_PROPERTY(QString closeLabel READ closeLabel CONSTANT)
    Q_PROPERTY(QString addEventLabel READ addEventLabel CONSTANT)
    Q_PROPERTY(QString editEventLabel READ editEventLabel CONSTANT)
    Q_PROPERTY(QString deleteEventLabel READ deleteEventLabel CONSTANT)
    Q_PROPERTY(QString saveEventLabel READ saveEventLabel CONSTANT)
    Q_PROPERTY(QString emergencyLabel READ emergencyLabel CONSTANT)
    Q_PROPERTY(QString skinChipLabel READ skinChipLabel NOTIFY skinChipChanged)
    Q_PROPERTY(QString eventTimePlaceholder READ eventTimePlaceholder CONSTANT)
    Q_PROPERTY(QString eventEndPlaceholder READ eventEndPlaceholder CONSTANT)
    Q_PROPERTY(QString eventTitlePlaceholder READ eventTitlePlaceholder CONSTANT)
    Q_PROPERTY(QString eventNotePlaceholder READ eventNotePlaceholder CONSTANT)
    Q_PROPERTY(QString eventDressPlaceholder READ eventDressPlaceholder CONSTANT)
    Q_PROPERTY(QString eventCostPlaceholder READ eventCostPlaceholder CONSTANT)
    Q_PROPERTY(QString eventBookingRefPlaceholder READ eventBookingRefPlaceholder CONSTANT)
    Q_PROPERTY(QString cashRequiredLabel READ cashRequiredLabel CONSTANT)
    Q_PROPERTY(QStringList exposureChoices READ exposureChoices CONSTANT)
    Q_PROPERTY(QStringList activityLevelChoices READ activityLevelChoices CONSTANT)
    Q_PROPERTY(bool selectedCanEdit READ selectedCanEdit NOTIFY detailChanged)
    Q_PROPERTY(QString selectedEventId READ selectedEventId NOTIFY detailChanged)
    Q_PROPERTY(QString selectedStartHhmm READ selectedStartHhmm NOTIFY detailChanged)
    Q_PROPERTY(QString selectedEndHhmm READ selectedEndHhmm NOTIFY detailChanged)
    Q_PROPERTY(QString selectedRawNote READ selectedRawNote NOTIFY detailChanged)
    Q_PROPERTY(QString selectedDressCode READ selectedDressCode NOTIFY detailChanged)
    Q_PROPERTY(QString selectedExposure READ selectedExposure NOTIFY detailChanged)
    Q_PROPERTY(QString selectedActivityLevel READ selectedActivityLevel NOTIFY detailChanged)
    Q_PROPERTY(QString selectedCost READ selectedCost NOTIFY detailChanged)
    Q_PROPERTY(QString selectedBookingRef READ selectedBookingRef NOTIFY detailChanged)
    Q_PROPERTY(bool selectedCashRequired READ selectedCashRequired NOTIFY detailChanged)
    Q_PROPERTY(bool canGoPrev READ canGoPrev NOTIFY journalChanged)
    Q_PROPERTY(bool canGoNext READ canGoNext NOTIFY journalChanged)
    Q_PROPERTY(bool isLiveDay READ isLiveDay NOTIFY journalChanged)

public:
    // No default argument on purpose: Qt picks the default constructor over
    // create() when one exists, and this singleton must be built by create().
    explicit TodayViewModel(QObject *parent);

    /// Builds the QML singleton and wires it to the process fixture repository.
    static TodayViewModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    void setTripRepository(ITripRepository *repo);
    ITripRepository *tripRepository() const { return m_repo; }

    /// Non-owning. Tests pass FakeArtworkTransport + AssetChannel.
    void setArtworkChannel(AssetChannel *channel);
    /// Non-owning. today-hero lines go here. Empty means the line is not written.
    void setPipelineLog(IPipelineLog *log);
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
    DayEventStore *dayEventStore() const { return m_diary.store(); }

    QString dateLabel() const;
    QString currentDateIso() const;
    QString fixtureBanner() const;
    /// app-spec 5.2 chip. Empty while the day is live, idle, or still checking;
    /// a glyph once the repository is serving rows it could not refresh (K5).
    QString syncChip() const;
    SyncFault syncFault() const;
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
    QString clockChangeAdvisory() const;
    QString activeCategory() const;
    void setActiveCategory(const QString &category);
    QStringList categoryChoices() const { return m_categoryChoices; }
    bool lookLock() const;

    QAbstractItemModel *occasions() const;
    int selectedOccasion() const { return m_selectedOccasion; }
    void setSelectedOccasion(int index);
    QString detailTime() const;
    QString detailName() const;
    QString detailBody() const;
    QString detailHeroSource() const;
    QString closeLabel() const;
    QString addEventLabel() const { return QStringLiteral("Add event"); }
    QString editEventLabel() const { return QStringLiteral("Edit"); }
    QString deleteEventLabel() const { return QStringLiteral("Delete"); }
    QString saveEventLabel() const { return QStringLiteral("Save"); }
    QString emergencyLabel() const { return QStringLiteral("Emergency"); }
    QString skinChipLabel() const;
    QString eventTimePlaceholder() const { return QStringLiteral("HH:mm"); }
    QString eventEndPlaceholder() const { return QStringLiteral("End HH:mm"); }
    QString eventTitlePlaceholder() const { return QStringLiteral("Title"); }
    QString eventNotePlaceholder() const { return QStringLiteral("Note"); }
    QString eventDressPlaceholder() const { return QStringLiteral("Dress code"); }
    QString eventCostPlaceholder() const { return QStringLiteral("Cost (e.g. 45 EUR)"); }
    QString eventBookingRefPlaceholder() const { return QStringLiteral("Booking ref"); }
    QString cashRequiredLabel() const { return QStringLiteral("Cash required"); }
    QStringList exposureChoices() const;
    QStringList activityLevelChoices() const;
    bool selectedCanEdit() const;
    QString selectedEventId() const;
    QString selectedStartHhmm() const;
    QString selectedEndHhmm() const;
    QString selectedRawNote() const;
    QString selectedDressCode() const;
    QString selectedExposure() const;
    QString selectedActivityLevel() const;
    QString selectedCost() const;
    QString selectedBookingRef() const;
    bool selectedCashRequired() const;

    /// TP-15. Traveler diary write. Empty day stays empty until this is called.
    /// Scope is always trip Scope A (TP-16) — no share-some UI.
    Q_INVOKABLE QString addEvent(const QString &startHhmm, const QString &name,
                                 const QString &note = QString());
    Q_INVOKABLE QString saveRichEvent(const QString &existingId,
                                      const QString &startHhmm,
                                      const QString &endHhmm,
                                      const QString &name,
                                      const QString &note,
                                      const QString &dressCode,
                                      const QString &exposure,
                                      const QString &activityLevel,
                                      const QString &cost,
                                      const QString &bookingRef,
                                      bool cashRequired);
    Q_INVOKABLE void removeEvent(const QString &id);
    Q_INVOKABLE bool deleteSelectedEvent();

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
    void categoriesChanged();
    void occasionsChanged();
    void selectedOccasionChanged();
    void detailChanged();
    void artworkStateChanged();
    void syncChanged();
    void skinChipChanged();

private slots:
    void onPollTimeout();

private:
    void notifyAll();
    /// Brief 11 K13 and K22. The whole diary repaint: take the rows the
    /// repository already resolved, decide which row stays open, and tell QML.
    /// It performs no I/O, starts no timer and asks the repository for nothing
    /// but its answer - the request, the 60 s re-list and the prefetch walk all
    /// live behind ITripRepository (K23, K24). Traveler rows come from DiaryVM.
    void paintDiary();
    /// The repository's answer for the visible day, or null when it has none.
    const DayRow *visibleDayRow() const;
    /// That day's port name. The hero memory and heroSource key on it (K27).
    QString visiblePortName() const;

    ITripRepository *m_repo{nullptr};
    DayArtworkCoordinator m_artwork;
    DiaryVM m_diary;
    ActiveDay m_active;
    OccasionModel m_occasions;
    int m_selectedOccasion{-1};
    /// The date the diary last painted. K22 reads it to tell a same-day refresh
    /// (keep the open row) from a day flip (close the sheet).
    QDate m_paintedDate;
    /// Empty until paintDiary names a category. All shows every row.
    QString m_activeCategory;
    QStringList m_categoryChoices;
};
