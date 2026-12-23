#pragma once

#include "ITripRepository.h"
#include "SegmentCatalogStore.h"
#include "plan/CabinScorerService.h"
#include "plan/FlightSandboxService.h"
#include "plan/GroupCoordinationService.h"
#include "plan/PlanMapListModel.h"

#include <QAbstractListModel>
#include <QDate>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

struct UpcomingPortView {
    QString portTitle;
    QDate date;
    QString vehicleName;
};

class UpcomingPortModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Role {
        PortTitleRole = Qt::UserRole + 1,
        DateRole,
        VehicleNameRole
    };

    explicit UpcomingPortModel(QObject *parent = nullptr);

    void setRows(const QVector<UpcomingPortView> &rows);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    QVector<UpcomingPortView> m_rows;
};

struct SegmentRowView {
    SegmentCatalogEntry entry;
    QString vehicleName;
    int clockOffsetMin{0};
    QString dateSpan;
    QString clockOffsetLabel;
    QString summaryLine;
};

class SegmentListModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Role {
        IdRole = Qt::UserRole + 1,
        KindRole,
        KindLabelRole,
        OperatorRole,
        VehicleRole,
        StartIsoRole,
        EndIsoRole,
        DateSpanRole,
        ClockOffsetMinRole,
        ClockOffsetLabelRole,
        SummaryLineRole
    };

    explicit SegmentListModel(QObject *parent = nullptr);
    void setRows(const QVector<SegmentRowView> &rows);
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    QVector<SegmentRowView> m_rows;
};

/// Plan home (TP-14): trip hero, add-to-trip tiles, interactive segments, ports,
/// group coordination, flight what-if sandbox, and structural cabin scorer.
class PlanViewModel : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Plan)
    QML_SINGLETON

    Q_PROPERTY(int totalDays READ totalDays NOTIFY dataChanged)
    Q_PROPERTY(int seaDaysCount READ seaDaysCount NOTIFY dataChanged)
    Q_PROPERTY(int portDaysCount READ portDaysCount NOTIFY dataChanged)
    Q_PROPERTY(int currentDayNumber READ currentDayNumber NOTIFY dataChanged)
    Q_PROPERTY(int portsVisited READ portsVisited NOTIFY dataChanged)
    Q_PROPERTY(QAbstractItemModel *upcomingPorts READ upcomingPorts NOTIFY dataChanged)

    Q_PROPERTY(QString tripName READ tripName NOTIFY tripChromeChanged)
    Q_PROPERTY(QString tripKindLabel READ tripKindLabel NOTIFY tripChromeChanged)
    Q_PROPERTY(QString tripDateSpan READ tripDateSpan NOTIFY tripChromeChanged)
    Q_PROPERTY(int segmentCount READ segmentCount NOTIFY segmentsChanged)
    Q_PROPERTY(QAbstractItemModel *segments READ segments NOTIFY segmentsChanged)
    Q_PROPERTY(bool hasSailSegment READ hasSailSegment NOTIFY segmentsChanged)
    Q_PROPERTY(QVariantList segmentKindOptions READ segmentKindOptions CONSTANT)

    // Sub-tab labels on PortsTab.qml
    Q_PROPERTY(QString subTabPortsLabel READ subTabPortsLabel CONSTANT)
    Q_PROPERTY(QString subTabGroupLabel READ subTabGroupLabel CONSTANT)
    Q_PROPERTY(QString subTabFlightsLabel READ subTabFlightsLabel CONSTANT)
    Q_PROPERTY(QString subTabCabinsLabel READ subTabCabinsLabel CONSTANT)

    // Existing PlanScreen chrome
    Q_PROPERTY(QString cruiseTileLabel READ cruiseTileLabel CONSTANT)
    Q_PROPERTY(QString flightTileLabel READ flightTileLabel CONSTANT)
    Q_PROPERTY(QString hotelTileLabel READ hotelTileLabel CONSTANT)
    Q_PROPERTY(QString otherTileLabel READ otherTileLabel CONSTANT)
    Q_PROPERTY(QString segmentsSectionLabel READ segmentsSectionLabel CONSTANT)
    Q_PROPERTY(QString addSegmentLabel READ addSegmentLabel CONSTANT)
    Q_PROPERTY(QString newSegmentTitle READ newSegmentTitle CONSTANT)
    Q_PROPERTY(QString editSegmentTitle READ editSegmentTitle CONSTANT)
    Q_PROPERTY(QString operatorPlaceholder READ operatorPlaceholder CONSTANT)
    Q_PROPERTY(QString vehiclePlaceholder READ vehiclePlaceholder CONSTANT)
    Q_PROPERTY(QString startPlaceholder READ startPlaceholder CONSTANT)
    Q_PROPERTY(QString endPlaceholder READ endPlaceholder CONSTANT)
    Q_PROPERTY(QString clockOffsetTitle READ clockOffsetTitle CONSTANT)
    Q_PROPERTY(QString minusOffsetLabel READ minusOffsetLabel CONSTANT)
    Q_PROPERTY(QString plusOffsetLabel READ plusOffsetLabel CONSTANT)
    Q_PROPERTY(QString editActionLabel READ editActionLabel CONSTANT)
    Q_PROPERTY(QString deleteActionLabel READ deleteActionLabel CONSTANT)
    Q_PROPERTY(QString saveActionLabel READ saveActionLabel CONSTANT)
    Q_PROPERTY(QString cancelActionLabel READ cancelActionLabel CONSTANT)
    Q_PROPERTY(QString portsSectionLabel READ portsSectionLabel CONSTANT)

    // Group coordination models & chrome
    Q_PROPERTY(QAbstractItemModel *groupCabins READ groupCabins NOTIFY groupChanged)
    Q_PROPERTY(int groupCabinsCount READ groupCabinsCount NOTIFY groupChanged)
    Q_PROPERTY(QAbstractItemModel *meetingPoints READ meetingPoints NOTIFY groupChanged)
    Q_PROPERTY(int meetingPointsCount READ meetingPointsCount NOTIFY groupChanged)
    Q_PROPERTY(QAbstractItemModel *excursionTallies READ excursionTallies NOTIFY groupChanged)
    Q_PROPERTY(int excursionTalliesCount READ excursionTalliesCount NOTIFY groupChanged)
    Q_PROPERTY(QString splitPartyOverview READ splitPartyOverview NOTIFY groupChanged)
    Q_PROPERTY(QAbstractItemModel *partyTasks READ partyTasks NOTIFY groupChanged)
    Q_PROPERTY(int partyTasksCount READ partyTasksCount NOTIFY groupChanged)

    Q_PROPERTY(QString groupCabinsTitle READ groupCabinsTitle CONSTANT)
    Q_PROPERTY(QString groupAddCabinLabel READ groupAddCabinLabel CONSTANT)
    Q_PROPERTY(QString groupCabinPlaceholder READ groupCabinPlaceholder CONSTANT)
    Q_PROPERTY(QString groupDeckPlaceholder READ groupDeckPlaceholder CONSTANT)
    Q_PROPERTY(QString groupShipPlaceholder READ groupShipPlaceholder CONSTANT)
    Q_PROPERTY(QString groupTravelersPlaceholder READ groupTravelersPlaceholder CONSTANT)
    Q_PROPERTY(QString groupNotesPlaceholder READ groupNotesPlaceholder CONSTANT)
    Q_PROPERTY(QString groupEmptyCabinsLine READ groupEmptyCabinsLine CONSTANT)
    Q_PROPERTY(QString groupMeetingsTitle READ groupMeetingsTitle CONSTANT)
    Q_PROPERTY(QString groupAddMeetingLabel READ groupAddMeetingLabel CONSTANT)
    Q_PROPERTY(QString groupDayPlaceholder READ groupDayPlaceholder CONSTANT)
    Q_PROPERTY(QString groupTimePlaceholder READ groupTimePlaceholder CONSTANT)
    Q_PROPERTY(QString groupPlacePlaceholder READ groupPlacePlaceholder CONSTANT)
    Q_PROPERTY(QString groupFallbackPlaceholder READ groupFallbackPlaceholder CONSTANT)
    Q_PROPERTY(QString groupEmptyMeetingsLine READ groupEmptyMeetingsLine CONSTANT)
    Q_PROPERTY(QString groupVotesTitle READ groupVotesTitle CONSTANT)
    Q_PROPERTY(QString groupAddVoteLabel READ groupAddVoteLabel CONSTANT)
    Q_PROPERTY(QString groupVoterPlaceholder READ groupVoterPlaceholder CONSTANT)
    Q_PROPERTY(QString groupActivityPlaceholder READ groupActivityPlaceholder CONSTANT)
    Q_PROPERTY(QString groupTasksTitle READ groupTasksTitle CONSTANT)
    Q_PROPERTY(QString groupAddTaskLabel READ groupAddTaskLabel CONSTANT)
    Q_PROPERTY(QString groupTaskItemPlaceholder READ groupTaskItemPlaceholder CONSTANT)
    Q_PROPERTY(QString groupAssignedPlaceholder READ groupAssignedPlaceholder CONSTANT)
    Q_PROPERTY(QString groupEmptyTasksLine READ groupEmptyTasksLine CONSTANT)

    // Flight sandbox models & chrome
    Q_PROPERTY(QAbstractItemModel *flightOptions READ flightOptions NOTIFY flightsChanged)
    Q_PROPERTY(int flightOptionsCount READ flightOptionsCount NOTIFY flightsChanged)
    Q_PROPERTY(QString bestOptionSummaryLine READ bestOptionSummaryLine NOTIFY flightsChanged)

    Q_PROPERTY(QString flightSandboxTitle READ flightSandboxTitle CONSTANT)
    Q_PROPERTY(QString flightAddOptionLabel READ flightAddOptionLabel CONSTANT)
    Q_PROPERTY(QString flightLabelPlaceholder READ flightLabelPlaceholder CONSTANT)
    Q_PROPERTY(QString flightAirlinePlaceholder READ flightAirlinePlaceholder CONSTANT)
    Q_PROPERTY(QString flightRoutePlaceholder READ flightRoutePlaceholder CONSTANT)
    Q_PROPERTY(QString flightPricePlaceholder READ flightPricePlaceholder CONSTANT)
    Q_PROPERTY(QString flightHotelPlaceholder READ flightHotelPlaceholder CONSTANT)
    Q_PROPERTY(QString flightStopsPlaceholder READ flightStopsPlaceholder CONSTANT)
    Q_PROPERTY(QString flightLayoverPlaceholder READ flightLayoverPlaceholder CONSTANT)
    Q_PROPERTY(QString flightArrivalHourPlaceholder READ flightArrivalHourPlaceholder CONSTANT)
    Q_PROPERTY(QString flightDeadlineHourPlaceholder READ flightDeadlineHourPlaceholder CONSTANT)
    Q_PROPERTY(QString flightSameDayLabel READ flightSameDayLabel CONSTANT)
    Q_PROPERTY(QString flightOneDayEarlyLabel READ flightOneDayEarlyLabel CONSTANT)
    Q_PROPERTY(QString flightTwoDaysEarlyLabel READ flightTwoDaysEarlyLabel CONSTANT)
    Q_PROPERTY(QString flightEmbarkModeLabel READ flightEmbarkModeLabel CONSTANT)
    Q_PROPERTY(QString flightReturnModeLabel READ flightReturnModeLabel CONSTANT)

    // Cabin scorer models & chrome
    Q_PROPERTY(QAbstractItemModel *cabinCandidates READ cabinCandidates NOTIFY cabinsChanged)
    Q_PROPERTY(int cabinCandidatesCount READ cabinCandidatesCount NOTIFY cabinsChanged)
    Q_PROPERTY(QString cabinComparisonSummaryLine READ cabinComparisonSummaryLine NOTIFY cabinsChanged)
    Q_PROPERTY(QStringList supportedCruiseShips READ supportedCruiseShips CONSTANT)
    Q_PROPERTY(QVariantList cabinZoneOptions READ cabinZoneOptions CONSTANT)
    Q_PROPERTY(QVariantList cabinSideOptions READ cabinSideOptions CONSTANT)
    Q_PROPERTY(QVariantList cabinCategoryOptions READ cabinCategoryOptions CONSTANT)

    Q_PROPERTY(QString cabinScorerTitle READ cabinScorerTitle CONSTANT)
    Q_PROPERTY(QString cabinScoreButtonLabel READ cabinScoreButtonLabel CONSTANT)
    Q_PROPERTY(QString cabinNumberPlaceholder READ cabinNumberPlaceholder CONSTANT)
    Q_PROPERTY(QString cabinDeckPlaceholder READ cabinDeckPlaceholder CONSTANT)
    Q_PROPERTY(QString cabinConnectingLabel READ cabinConnectingLabel CONSTANT)
    Q_PROPERTY(QString cabinAdjoiningGroupLabel READ cabinAdjoiningGroupLabel CONSTANT)

public:
    explicit PlanViewModel(QObject *parent);
    explicit PlanViewModel(SegmentCatalogStore *segments, QObject *parent = nullptr);

    static PlanViewModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);
    static SegmentCatalogStore *defaultSegmentStore();

    void setTripRepository(ITripRepository *repo);
    ITripRepository *tripRepository() const { return m_trips; }

    void setSegmentStore(SegmentCatalogStore *store);
    SegmentCatalogStore *segmentStore() const { return m_segments; }

    void setPlanStorageDir(const QString &dirPath);
    void setVotesFilePath(const QString &votesPath);

    GroupCoordinationService &groupService() { return m_groupService; }
    FlightSandboxService &flightService() { return m_flightService; }
    CabinScorerService &cabinService() { return m_cabinService; }

    int totalDays() const { return m_totalDays; }
    int seaDaysCount() const { return m_seaDays; }
    int portDaysCount() const { return m_portDays; }
    int currentDayNumber() const { return m_currentDayNumber; }
    int portsVisited() const { return m_portsVisited; }
    QAbstractItemModel *upcomingPorts() const;

    QString tripName() const { return m_tripName; }
    QString tripKindLabel() const { return m_tripKindLabel; }
    QString tripDateSpan() const { return m_tripDateSpan; }
    int segmentCount() const;
    QAbstractItemModel *segments() const;
    bool hasSailSegment() const;
    QVariantList segmentKindOptions() const;

    QString subTabPortsLabel() const { return QStringLiteral("Plan"); }
    QString subTabGroupLabel() const { return QStringLiteral("Group"); }
    QString subTabFlightsLabel() const { return QStringLiteral("Flights"); }
    QString subTabCabinsLabel() const { return QStringLiteral("Cabins"); }

    QString cruiseTileLabel() const { return QStringLiteral("Cruise"); }
    QString flightTileLabel() const { return QStringLiteral("Flight"); }
    QString hotelTileLabel() const { return QStringLiteral("Hotel"); }
    QString otherTileLabel() const { return QStringLiteral("Other"); }
    QString segmentsSectionLabel() const { return QStringLiteral("Segments"); }
    QString addSegmentLabel() const { return QStringLiteral("Add segment"); }
    QString newSegmentTitle() const { return QStringLiteral("New segment"); }
    QString editSegmentTitle() const { return QStringLiteral("Edit segment"); }
    QString operatorPlaceholder() const { return QStringLiteral("Operator"); }
    QString vehiclePlaceholder() const { return QStringLiteral("Ship / flight / vehicle"); }
    QString startPlaceholder() const { return QStringLiteral("Start (YYYY-MM-DD)"); }
    QString endPlaceholder() const { return QStringLiteral("End (YYYY-MM-DD)"); }
    QString clockOffsetTitle() const { return QStringLiteral("Clock offset"); }
    QString minusOffsetLabel() const { return QStringLiteral("-30m"); }
    QString plusOffsetLabel() const { return QStringLiteral("+30m"); }
    QString editActionLabel() const { return QStringLiteral("Edit"); }
    QString deleteActionLabel() const { return QStringLiteral("Delete"); }
    QString saveActionLabel() const { return QStringLiteral("Save"); }
    QString cancelActionLabel() const { return QStringLiteral("Cancel"); }
    QString portsSectionLabel() const { return QStringLiteral("Ports"); }

    // Group coordination getters
    QAbstractItemModel *groupCabins() const;
    int groupCabinsCount() const { return m_groupCabinsModel.rowCount(); }
    QAbstractItemModel *meetingPoints() const;
    int meetingPointsCount() const { return m_meetingPointsModel.rowCount(); }
    QAbstractItemModel *excursionTallies() const;
    int excursionTalliesCount() const { return m_excursionTalliesModel.rowCount(); }
    QString splitPartyOverview() const { return m_splitPartyOverview; }
    QAbstractItemModel *partyTasks() const;
    int partyTasksCount() const { return m_partyTasksModel.rowCount(); }

    QString groupCabinsTitle() const { return QStringLiteral("Sleeping cabins"); }
    QString groupAddCabinLabel() const { return QStringLiteral("Add cabin"); }
    QString groupCabinPlaceholder() const { return QStringLiteral("Cabin number"); }
    QString groupDeckPlaceholder() const { return QStringLiteral("Deck"); }
    QString groupShipPlaceholder() const { return QStringLiteral("Ship"); }
    QString groupTravelersPlaceholder() const { return QStringLiteral("Travelers (comma-separated)"); }
    QString groupNotesPlaceholder() const { return QStringLiteral("Notes"); }
    QString groupEmptyCabinsLine() const { return QStringLiteral("No cabin assignments yet."); }
    QString groupMeetingsTitle() const { return QStringLiteral("Offline meeting points"); }
    QString groupAddMeetingLabel() const { return QStringLiteral("Add meetup"); }
    QString groupDayPlaceholder() const { return QStringLiteral("Day (YYYY-MM-DD)"); }
    QString groupTimePlaceholder() const { return QStringLiteral("Meet time"); }
    QString groupPlacePlaceholder() const { return QStringLiteral("Meeting spot"); }
    QString groupFallbackPlaceholder() const { return QStringLiteral("Fallback plan"); }
    QString groupEmptyMeetingsLine() const { return QStringLiteral("No offline meeting points set."); }
    QString groupVotesTitle() const { return QStringLiteral("Excursion votes"); }
    QString groupAddVoteLabel() const { return QStringLiteral("Record pick"); }
    QString groupVoterPlaceholder() const { return QStringLiteral("Traveler"); }
    QString groupActivityPlaceholder() const { return QStringLiteral("Top activity"); }
    QString groupTasksTitle() const { return QStringLiteral("Shared party tasks"); }
    QString groupAddTaskLabel() const { return QStringLiteral("Add task"); }
    QString groupTaskItemPlaceholder() const { return QStringLiteral("Item or task"); }
    QString groupAssignedPlaceholder() const { return QStringLiteral("Assigned to"); }
    QString groupEmptyTasksLine() const { return QStringLiteral("No shared party tasks yet."); }

    // Flight sandbox getters
    QAbstractItemModel *flightOptions() const;
    int flightOptionsCount() const { return m_flightOptionsModel.rowCount(); }
    QString bestOptionSummaryLine() const { return m_bestOptionSummaryLine; }

    QString flightSandboxTitle() const { return QStringLiteral("Flight what-if sandbox"); }
    QString flightAddOptionLabel() const { return QStringLiteral("Save option"); }
    QString flightLabelPlaceholder() const { return QStringLiteral("Option label"); }
    QString flightAirlinePlaceholder() const { return QStringLiteral("Airline"); }
    QString flightRoutePlaceholder() const { return QStringLiteral("Route"); }
    QString flightPricePlaceholder() const { return QStringLiteral("Airfare USD"); }
    QString flightHotelPlaceholder() const { return QStringLiteral("Hotel/night USD"); }
    QString flightStopsPlaceholder() const { return QStringLiteral("Stops"); }
    QString flightLayoverPlaceholder() const { return QStringLiteral("Layover min"); }
    QString flightArrivalHourPlaceholder() const { return QStringLiteral("Land / depart hr"); }
    QString flightDeadlineHourPlaceholder() const { return QStringLiteral("All-aboard / gangway hr"); }
    QString flightSameDayLabel() const { return QStringLiteral("Same day"); }
    QString flightOneDayEarlyLabel() const { return QStringLiteral("1 day early"); }
    QString flightTwoDaysEarlyLabel() const { return QStringLiteral("2 days early"); }
    QString flightEmbarkModeLabel() const { return QStringLiteral("Embark arrival"); }
    QString flightReturnModeLabel() const { return QStringLiteral("Disembark return"); }

    // Cabin scorer getters
    QAbstractItemModel *cabinCandidates() const;
    int cabinCandidatesCount() const { return m_cabinCandidatesModel.rowCount(); }
    QString cabinComparisonSummaryLine() const { return m_cabinComparisonSummaryLine; }
    QStringList supportedCruiseShips() const { return CabinScorerService::supportedShips(); }
    QVariantList cabinZoneOptions() const;
    QVariantList cabinSideOptions() const;
    QVariantList cabinCategoryOptions() const;

    QString cabinScorerTitle() const { return QStringLiteral("Deck-plan cabin scorer"); }
    QString cabinScoreButtonLabel() const { return QStringLiteral("Score cabin"); }
    QString cabinNumberPlaceholder() const { return QStringLiteral("Cabin number"); }
    QString cabinDeckPlaceholder() const { return QStringLiteral("Deck (5-19)"); }
    QString cabinConnectingLabel() const { return QStringLiteral("Connecting door"); }
    QString cabinAdjoiningGroupLabel() const { return QStringLiteral("With our group"); }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void refreshModules();
    /// Bind trip chrome from TripGate (name/kind/dates).
    Q_INVOKABLE void setActiveTrip(const QString &id, const QString &name,
                                   const QString &kind, const QString &startIso,
                                   const QString &endIso);

    /// Cruise → segments.kind sail (product-spec §3.1). Idempotent per trip.
    Q_INVOKABLE QString addCruise(const QString &operatorName = QString());
    /// Flight → segments.kind flight; C++ tests call directly.
    Q_INVOKABLE QString addFlightSegment();
    /// Hotel → segments.kind stay; C++ tests call directly.
    Q_INVOKABLE QString addStaySegment();
    /// Opens TravelItemSheet without pre-creating an orphan blank segment.
    Q_INVOKABLE void requestFlightSheet();
    Q_INVOKABLE void requestHotelSheet();
    /// Other → segments.kind drive.
    Q_INVOKABLE QString addDriveSegment();
    Q_INVOKABLE QString saveSegmentDetails(const QString &segmentId,
                                           const QString &kind,
                                           const QString &operatorName,
                                           const QString &vehicleName,
                                           const QString &startIso,
                                           const QString &endIso,
                                           int clockOffsetMin);
    Q_INVOKABLE QString formatClockOffset(int minutes) const;
    Q_INVOKABLE bool removeSegment(const QString &id);

    // Group coordination invokables
    Q_INVOKABLE QString saveGroupCabin(const QString &id,
                                       const QString &cabinNumber,
                                       const QString &deck,
                                       const QString &shipName,
                                       const QString &travelersCsv,
                                       const QString &notes);
    Q_INVOKABLE bool removeGroupCabin(const QString &id);

    Q_INVOKABLE QString saveMeetingPoint(const QString &id,
                                         const QString &dayIso,
                                         const QString &timeHhmm,
                                         const QString &place,
                                         const QString &fallbackNote);
    Q_INVOKABLE bool removeMeetingPoint(const QString &id);

    Q_INVOKABLE QString recordGroupVote(const QString &dayKey,
                                        const QString &traveler,
                                        const QString &activity,
                                        int rank = 1);

    Q_INVOKABLE QString savePartyTask(const QString &id,
                                      const QString &item,
                                      const QString &assignedTo);
    Q_INVOKABLE bool togglePartyTask(const QString &id);
    Q_INVOKABLE bool removePartyTask(const QString &id);

    // Flight sandbox invokables
    Q_INVOKABLE QString saveFlightOption(const QString &id,
                                         const QString &label,
                                         const QString &airline,
                                         const QString &route,
                                         double priceUsd,
                                         int stops,
                                         int shortestLayoverMin,
                                         int arrivalDaysBeforeEmbark,
                                         double arrivalHour,
                                         double allAboardHour,
                                         double hotelCostUsd,
                                         bool isDisembarkReturn,
                                         double departureHour,
                                         double gangwayOpenHour);
    Q_INVOKABLE bool removeFlightOption(const QString &id);

    // Cabin scorer invokables
    Q_INVOKABLE QString saveCabinCandidate(const QString &id,
                                           const QString &shipName,
                                           const QString &cabinNumber,
                                           int deck,
                                           const QString &zone,
                                           const QString &side,
                                           const QString &category,
                                           bool connectingDoor,
                                           bool travelingWithAdjoining);
    Q_INVOKABLE bool removeCabinCandidate(const QString &id);
    Q_INVOKABLE QVariantMap previewCabinScore(const QString &shipName,
                                              const QString &cabinNumber,
                                              int deck,
                                              const QString &zone,
                                              const QString &side,
                                              const QString &category,
                                              bool connectingDoor,
                                              bool travelingWithAdjoining) const;

    static bool isKnownSegmentKind(const QString &kind);
    static QString segmentKindLabel(const QString &kind);

signals:
    void dataChanged();
    void tripChromeChanged();
    void segmentsChanged();
    void groupChanged();
    void flightsChanged();
    void cabinsChanged();
    void openFlightSheet();
    void openHotelSheet();

private:
    void applySnapshot();
    void reloadSegments();
    void syncModuleStorageDir();
    void reloadGroupModels();
    void reloadFlightModels();
    void reloadCabinModels();
    QString addSegment(const QString &kind, const QString &operatorName);

    ITripRepository *m_trips{nullptr};
    SegmentCatalogStore *m_segments{nullptr};
    bool m_ownsSegments{false};
    QString m_explicitStorageDir;

    UpcomingPortModel m_upcomingPorts;
    SegmentListModel m_segmentModel;

    GroupCoordinationService m_groupService;
    FlightSandboxService m_flightService;
    CabinScorerService m_cabinService;

    PlanMapListModel m_groupCabinsModel;
    PlanMapListModel m_meetingPointsModel;
    PlanMapListModel m_excursionTalliesModel;
    PlanMapListModel m_partyTasksModel;
    PlanMapListModel m_flightOptionsModel;
    PlanMapListModel m_cabinCandidatesModel;

    QString m_splitPartyOverview;
    QString m_bestOptionSummaryLine;
    QString m_cabinComparisonSummaryLine;

    int m_totalDays{0};
    int m_seaDays{0};
    int m_portDays{0};
    int m_currentDayNumber{0};
    int m_portsVisited{0};

    QString m_activeTripId;
    QString m_tripName;
    QString m_tripKindLabel;
    QString m_tripDateSpan;
};
