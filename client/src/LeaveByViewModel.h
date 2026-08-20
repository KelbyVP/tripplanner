#pragma once

#include <QAbstractListModel>
#include <QColor>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QVector>

class ITripRepository;
class TripRepositorySignals;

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

/// What the Leave-by screen shows, including the ok / warn / alert ladder.
class LeaveByViewModel : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(LeaveBy)
    QML_SINGLETON

    Q_PROPERTY(QString leaveBy READ leaveBy NOTIFY fixtureChanged)
    Q_PROPERTY(bool hasLeaveBy READ hasLeaveBy NOTIFY fixtureChanged)
    Q_PROPERTY(QString leaveByMeta READ leaveByMeta NOTIFY fixtureChanged)
    Q_PROPERTY(QString clockLine READ clockLine NOTIFY fixtureChanged)
    Q_PROPERTY(QString locationTitle READ locationTitle NOTIFY fixtureChanged)
    Q_PROPERTY(QString locationMeta READ locationMeta NOTIFY fixtureChanged)
    Q_PROPERTY(QString slackLine READ slackLine NOTIFY fixtureChanged)
    Q_PROPERTY(QString positionLabel READ positionLabel NOTIFY fixtureChanged)
    Q_PROPERTY(QString groupTitle READ groupTitle NOTIFY fixtureChanged)
    Q_PROPERTY(double journeyProgress READ journeyProgress NOTIFY fixtureChanged)
    Q_PROPERTY(QAbstractItemModel *groupRows READ groupRows NOTIFY fixtureChanged)
    Q_PROPERTY(QString fixtureBanner READ fixtureBanner NOTIFY fixtureChanged)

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

    /// Builds the QML singleton and wires it to the shared repository.
    static LeaveByViewModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    void setRepository(ITripRepository *repo, TripRepositorySignals *repoSignals);

    QString leaveBy() const;
    bool hasLeaveBy() const;
    QString leaveByMeta() const;
    QString clockLine() const;
    QString locationTitle() const;
    QString locationMeta() const;
    QString slackLine() const;
    QString positionLabel() const;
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

    int slackMinutes() const;
    QColor borderColor() const;

    /// C++ test API. Not QML.
    QString borderState() const;
    int demoOffsetMinutes() const { return m_demoOffsetMinutes; }
    void setDemoOffsetMinutes(int minutes);
    void setDemoState(const QString &state);

signals:
    void fixtureChanged();

    void slackMinutesChanged();
    void borderStateChanged();
    void borderColorChanged();
    void demoOffsetMinutesChanged();

private:
    int effectiveSlack() const;
    void notifyAlertProperties();
    void notifyAll();
    void refreshGroupRows();

    ITripRepository *m_repo{nullptr};
    TripRepositorySignals *m_repoSignals{nullptr};
    GroupRowModel m_groupRows;
    int m_demoOffsetMinutes{0};
};
