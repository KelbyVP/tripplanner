#pragma once

#include "faces/EnrollmentPhoto.h"

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVector>

class FaceIndex;

class QAbstractItemModel;

class MemoriesViewModel;

class PeopleVM : public QObject
{
    Q_OBJECT
public:
    explicit PeopleVM(MemoriesViewModel &owner) : QObject(nullptr), m_owner(owner) {}
    void setFaceIndex(FaceIndex *faces);
    QAbstractItemModel *matches() const;
    QString noMatchLine() const;
    void setScope(const QString &scopeId);
    void enrollPerson(const QString &userId, const QVariantList &photos);
    void enrollPerson(const QString &userId, const QVector<EnrollmentPhoto> &photos);
    // PeopleVM 6
    void confirmMatch(const QString &faceId, const QString &userId);
    void findPerson(const QString &userId);
    void clearFind();

private:
    MemoriesViewModel &m_owner;
};
