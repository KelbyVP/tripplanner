#pragma once

#include <QDate>
#include <QString>
#include <QVector>

#include <optional>

/// Shared leave-by values. The engine (Feature) owns the formula; the cache
/// (Client) stores these types. Client must not include the engine header.

struct SubtractionRow
{
    QString label;
    int minutes{0};
    QString text;
};

inline bool operator==(const SubtractionRow &a, const SubtractionRow &b)
{
    return a.label == b.label && a.minutes == b.minutes && a.text == b.text;
}

inline bool operator!=(const SubtractionRow &a, const SubtractionRow &b)
{
    return !(a == b);
}

struct LeaveByInputs
{
    QString dayKind;
    QDate date;
    std::optional<int> segmentTimeOffsetMin;
    std::optional<int> allAboardMin;
    std::optional<int> arrivalMin;
    bool tender{false};
    int tenderBackMin{0};
    int gangwayQueueMin{0};
    bool packHit{false};
    int walkMin{0};
    int taxiMin{0};
    int contingencyWalkMin{0};
    int contingencyTaxiMin{0};
    QString portAgent;
    int bufferMin{15};
    QString mode{QStringLiteral("walk")};
};

struct LeaveBySnapshot
{
    bool hasLeaveBy{false};
    bool slackLive{false};
    QString unavailableReason;
    int leaveByMin{0};
    int slackMin{0};
    QString ladder{QStringLiteral("ok")};
    QString leaveByText;
    QString allAboardText;
    QString travelMeta;
    QString locationTitle;
    QString locationMeta;
    QString slackLine;
    QString clockLine;
    QString deviceClockLine;
    QString positionLabel;
    QString primaryAction;
    QString portAgent;
    double journeyProgress{0.0};
    QVector<SubtractionRow> rows;
    QString inputsHash;
    QString alarmState{QStringLiteral("not-scheduled")};
};

/// Bump when computeLeaveBy's rules change. Part of inputsHash so a bump
/// makes yesterday's cached hash miss.
constexpr int kEngineVersion = 1;
