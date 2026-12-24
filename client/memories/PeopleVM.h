#pragma once

#include "faces/EnrollmentPhoto.h"

#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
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
    QAbstractItemModel *enrollCandidates() const;
    QString noMatchLine() const;
    QString enrollStatusLine() const { return m_enrollStatusLine; }
    int selectedEnrollCount() const { return m_selectedEnrollIds.size(); }
    QStringList selectedEnrollIds() const { return m_selectedEnrollIds; }

    void rebuildCandidates();
    void toggleEnrollCandidate(const QString &captureId);
    bool enrollPersonFromCaptures(const QString &personId, const QStringList &captureIds);
    bool enrollSelectedCaptures(const QString &personId);

    void setScope(const QString &scopeId);
    void enrollPerson(const QString &userId, const QVariantList &photos);
    void enrollPerson(const QString &userId, const QVector<EnrollmentPhoto> &photos);
    void confirmMatch(const QString &faceId, const QString &userId);
    void confirmPersonMatch(const QString &captureId, const QString &faceId, const QString &userId);
    void findPerson(const QString &userId);
    void clearFind();

private:
    MemoriesViewModel &m_owner;
    QStringList m_selectedEnrollIds;
    QString m_enrollStatusLine;
    QHash<QString, QVector<QVector<float>>> m_fallbackGallery;
    QHash<QString, QSet<QString>> m_confirmedCaptures;
};
