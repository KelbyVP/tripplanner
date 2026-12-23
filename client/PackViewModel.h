#pragma once

#include "ITripRepository.h"
#include "PackItemStore.h"

#include <QAbstractListModel>
#include <QObject>
#include <QQmlEngine>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>

struct PackLineView {
    QString itemId;
    QString name;
    QString category;
    bool packed{false};
    bool worn{false};
    bool locked{false};
    bool isCustom{false};
    int coverCount{0};
    double weightKg{0.0};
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
        WhyRestRole,
        CategoryRole,
        LockedRole,
        IsCustomRole,
        WeightKgRole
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

/// Brief 17. Packing checklist + offline builder.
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

    Q_PROPERTY(QString prohibitedWarningLine READ prohibitedWarningLine NOTIFY prohibitedWarningChanged)
    Q_PROPERTY(double estimatedWeightKg READ totalEstimatedWeightKg NOTIFY linesChanged)
    Q_PROPERTY(QString estimatedWeightLine READ estimatedWeightLine NOTIFY linesChanged)
    Q_PROPERTY(QString selectedCategory READ selectedCategory WRITE setSelectedCategory NOTIFY selectedCategoryChanged)
    Q_PROPERTY(QStringList categoryChoices READ categoryChoices CONSTANT)

    Q_PROPERTY(QString generatePlanLabel READ generatePlanLabel CONSTANT)
    Q_PROPERTY(QString addCustomLabel READ addCustomLabel CONSTANT)
    Q_PROPERTY(QString customPlaceholderLabel READ customPlaceholderLabel CONSTANT)
    Q_PROPERTY(QString lockItemLabel READ lockItemLabel CONSTANT)
    Q_PROPERTY(QString unlockItemLabel READ unlockItemLabel CONSTANT)
    Q_PROPERTY(QString removeItemLabel READ removeItemLabel CONSTANT)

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

    QString prohibitedWarningLine() const { return m_prohibitedWarningLine; }
    QString estimatedWeightLine() const;
    QString selectedCategory() const { return m_selectedCategory; }
    void setSelectedCategory(const QString &category);
    QStringList categoryChoices() const;

    QString generatePlanLabel() const { return QStringLiteral("Build offline plan"); }
    QString addCustomLabel() const { return QStringLiteral("Add"); }
    QString customPlaceholderLabel() const { return QStringLiteral("Add packing item"); }
    QString lockItemLabel() const { return QStringLiteral("Lock"); }
    QString unlockItemLabel() const { return QStringLiteral("Locked"); }
    QString removeItemLabel() const { return QStringLiteral("Remove"); }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void setPacked(const QString &itemId, bool packed);
    Q_INVOKABLE QString addCustomItem(const QString &name,
                                      const QString &category = QStringLiteral("essential"));
    Q_INVOKABLE void removeCustomItem(const QString &itemId);
    Q_INVOKABLE void toggleItemLocked(const QString &itemId);
    Q_INVOKABLE bool isItemLocked(const QString &itemId) const;
    Q_INVOKABLE bool checkProhibitedItem(const QString &name);
    Q_INVOKABLE void generateOfflinePlan();
    Q_INVOKABLE double totalEstimatedWeightKg() const;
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
    void prohibitedWarningChanged();
    void selectedCategoryChanged();

private:
    void applySnapshot();
    void paintPlans(const QJsonArray &plans, const QJsonObject &states);
    void publishLuggageEstimate() const;
    static QString detectProhibitedWarning(const QString &name);

    ITripRepository *m_trips{nullptr};
    PackItemStore *m_customStore{nullptr};
    QString m_activeTripId;
    PackLineModel m_lines;
    PackLeaveModel m_leave;
    PackGapModel m_gaps;
    QVector<CustomPackItem> m_ephemeralItems;
    QSet<QString> m_ephemeralLocks;
    bool m_leaveOpen{false};
    QString m_travelerLabel;
    bool m_hasOtherTraveler{false};
    QString m_packState{QStringLiteral("idle")};
    bool m_canEdit{false};
    QString m_writeMessage;
    QString m_whyLead;
    QString m_whyRest;
    QString m_emptyKind;
    QString m_prohibitedWarningLine;
    QString m_selectedCategory{QStringLiteral("essential")};
};
