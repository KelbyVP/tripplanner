#pragma once

#include "DayBinder.h"
#include "MediaInstant.h"
#include "ScanProposal.h"
#include "ScanState.h"

#include <QByteArray>
#include <QMetaType>
#include <QObject>
#include <QString>
#include <QVector>

class EyeState;

enum class ScanAccess { Full, Partial, Legacy, Denied };

struct LibraryItem {
    QString itemId;
    QString filename;
    QString mime;
    QByteArray bytes;
    QByteArray thumbnail;
    QByteArray hashBits;
    qint64 generationAdded{0};
    qint64 dateAddedMs{0};
    qint64 dateTakenMs{0};
    qint64 mtimeMs{0};
    qint64 byteSize{0};
    QString relativePath;
    QString folderRoot;
    bool isVideo{false};
    int apiLevel{33};
    bool hasLocation{false};
    double lat{0};
    double lon{0};
    InstantInput instant;
};

class LibraryScanner : public QObject
{
    Q_OBJECT

public:
    explicit LibraryScanner(QObject *parent = nullptr);
    ~LibraryScanner() override;

    virtual void requestEnumerate() = 0;
    virtual ScanAccess access() const = 0;
    virtual void requestPermission() = 0;
    virtual int permissionPromptCount() const = 0;
    virtual QString mediaStoreVersion() const = 0;
    virtual int apiLevel() const = 0;

signals:
    void enumerated(const QVector<LibraryItem> &items);
};

struct ScanContext {
    ScanState *state{nullptr};
    EyeState *eyes{nullptr};
    TripWindow trip;
    QVector<DayOffset> days;
    QVector<OccasionWindow> occasions;
    bool versionChanged{false};
};

bool scanAllowed(ScanAccess access);
QVector<ScanProposal> buildProposals(const QVector<LibraryItem> &raw, const ScanContext &ctx,
                                     QVector<LibraryItem> *offered);

Q_DECLARE_METATYPE(LibraryItem)
Q_DECLARE_METATYPE(QVector<LibraryItem>)
