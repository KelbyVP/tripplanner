#pragma once

#include "ITripRepository.h"

#include <QAbstractListModel>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QVector>

struct PackLineView {
    QString itemId;
    QString name;
    QString category;
    bool packed{false};
    bool worn{false};
    int coverCount{0};
    QString reason;
    QString whyLead;
    QString whyRest;
};

struct PackLeaveView {
    QString name;
    QString reason;
    QString whyLead;
    QString whyRest;
};

struct PackGapView {
    QString reason;
    QString whyLead;
    QString whyRest;
};

class PackLineModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Role {
        ItemIdRole = Qt::UserRole + 1,
        NameRole,
        PackedRole,
        WornRole,
        CoverCountRole,
        ReasonRole,
        WhyLeadRole,
        WhyRestRole
    };
    explicit PackLineModel(QObject *parent = nullptr);
    void setRows(const QVector<PackLineView> &rows);
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    const QVector<PackLineView> &rows() const { return m_rows; }

private:
    QVector<PackLineView> m_rows;
};

class PackLeaveModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Role { NameRole = Qt::UserRole + 1, ReasonRole, WhyLeadRole, WhyRestRole };
    explicit PackLeaveModel(QObject *parent = nullptr);
    void setRows(const QVector<PackLeaveView> &rows);
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    QVector<PackLeaveView> m_rows;
};

class PackGapModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Role { ReasonRole = Qt::UserRole + 1, WhyLeadRole, WhyRestRole };
    explicit PackGapModel(QObject *parent = nullptr);
    void setRows(const QVector<PackGapView> &rows);
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    QVector<PackGapView> m_rows;
};

class PackItemStore;

/// Brief 17. Packing checklist. Painter only: ITripRepository is the one data
/// seam, augmented by local custom items for non-solver trips. No network,
/// no channel type, no item-name invention.
class PackViewModel : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Pack)
    QML_SINGLETON

    Q_PROPERTY(QAbstractItemModel *lines READ lines NOTIFY linesChanged)
    Q_PROPERTY(QAbstractItemModel *leaveOut READ leaveOut NOTIFY leaveChanged)
    Q_PROPERTY(QAbstractItemModel *gaps READ gaps NOTIFY gapsChanged)
    Q_PROPERTY(bool isEmpty READ isEmpty NOTIFY linesChanged)
    Q_PROPERTY(QString emptyLine READ emptyLine NOTIFY linesChanged)
    Q_PROPERTY(QString takeLabel READ takeLabel NOTIFY linesChanged)
    Q_PROPERTY(QString leaveLabel READ leaveLabel NOTIFY leaveChanged)
    Q_PROPERTY(bool leaveOpen READ leaveOpen WRITE setLeaveOpen NOTIFY leaveOpenChanged)
    Q_PROPERTY(int gapCount READ gapCount NOTIFY gapsChanged)
    Q_PROPERTY(QString gapBanner READ gapBanner NOTIFY gapsChanged)
    Q_PROPERTY(QString travelerLabel READ travelerLabel NOTIFY travelerChanged)
    Q_PROPERTY(bool hasOtherTraveler READ hasOtherTraveler NOTIFY travelerChanged)
    Q_PROPERTY(QString packState READ packState NOTIFY packStateChanged)
    Q_PROPERTY(bool canEdit READ canEdit NOTIFY canEditChanged)
    Q_PROPERTY(QString writeMessage READ writeMessage NOTIFY writeMessageChanged)
    Q_PROPERTY(QString whyLead READ whyLead NOTIFY whyChanged)
    Q_PROPERTY(QString whyRest READ whyRest NOTIFY whyChanged)
    Q_PROPERTY(QString fixtureBanner READ fixtureBanner CONSTANT)

public:
    explicit PackViewModel(QObject *parent);

    static PackViewModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    void setTripRepository(ITripRepository *repo);
    ITripRepository *tripRepository() const { return m_trips; }

    void setCustomStore(PackItemStore *store);
    PackItemStore *customStore() const { return m_customStore; }
    void setActiveTripId(const QString &tripId);
    QString activeTripId() const { return m_activeTripId; }

    QAbstractItemModel *lines() const;
    QAbstractItemModel *leaveOut() const;
    QAbstractItemModel *gaps() const;
    bool isEmpty() const;
    QString emptyLine() const;
    QString takeLabel() const;
    QString leaveLabel() const;
    bool leaveOpen() const { return m_leaveOpen; }
    void setLeaveOpen(bool open);
    int gapCount() const;
    QString gapBanner() const;
    QString travelerLabel() const;
    bool hasOtherTraveler() const;
    QString packState() const;
    bool canEdit() const;
    QString writeMessage() const;
    QString whyLead() const { return m_whyLead; }
    QString whyRest() const { return m_whyRest; }
    QString fixtureBanner() const;

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void setPacked(const QString &itemId, bool packed);
    Q_INVOKABLE QString addCustomItem(const QString &name,
                                      const QString &category = QStringLiteral("essential"));
    Q_INVOKABLE void removeCustomItem(const QString &itemId);
    Q_INVOKABLE void toggleLeave();
    Q_INVOKABLE void openWhy(const QString &lead, const QString &rest);
    Q_INVOKABLE void closeWhy();
    Q_INVOKABLE void switchTraveler();

signals:
    void linesChanged();
    void leaveChanged();
    void gapsChanged();
    void leaveOpenChanged();
    void travelerChanged();
    void packStateChanged();
    void canEditChanged();
    void writeMessageChanged();
    void whyChanged();

private:
    void applySnapshot();
    void paintPlans(const QJsonArray &plans, const QJsonObject &states);

    ITripRepository *m_trips{nullptr};
    PackItemStore *m_customStore{nullptr};
    QString m_activeTripId;
    PackLineModel m_lines;
    PackLeaveModel m_leave;
    PackGapModel m_gaps;
    bool m_leaveOpen{false};
    QString m_travelerLabel;
    bool m_hasOtherTraveler{false};
    QString m_packState{QStringLiteral("idle")};
    bool m_canEdit{false};
    QString m_writeMessage;
    QString m_whyLead;
    QString m_whyRest;
    QString m_emptyKind;
};
