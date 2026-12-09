#include "memories/PeopleVM.h"
#include "memories/MemoriesViewModel.h"
#include "faces/FaceModelSpec.h"
#include "faces/FaceSignature.h"
#include <QVariantMap>

void PeopleVM::setFaceIndex(FaceIndex *faces)
{
    if (m_owner.m_faces == faces)
        return;
    m_owner.m_faces = faces;
    emit m_owner.matchesChanged();
}

QAbstractItemModel *PeopleVM::matches() const
{
    return const_cast<MemoryListModel *>(&m_owner.m_matches);
}

QString PeopleVM::noMatchLine() const
{
    if (m_owner.m_findUserId.isEmpty())
        return {};
    return m_owner.m_matches.rowCount() == 0 ? QStringLiteral("Nobody matched.") : QString();
}

void PeopleVM::setScope(const QString &scopeId)
{
    m_owner.m_scopeName = scopeId;
    emit m_owner.scopeChanged();
    // The offer reads the scope: a new traveler is a different target, a
    // different decline, and a different space line.
    emit m_owner.driveChanged();
    if (!m_owner.m_findUserId.isEmpty())
        findPerson(m_owner.m_findUserId);
}

void PeopleVM::enrollPerson(const QString &userId, const QVariantList &photos)
{
    QVector<EnrollmentPhoto> take;
    for (const QVariant &value : photos) {
        EnrollmentPhoto photo;
        const QVariantMap body = value.toMap();
        photo.model = body.value(QStringLiteral("model")).toString();
        const QVariantList embedding = body.value(QStringLiteral("embedding")).toList();
        for (const QVariant &n : embedding)
            photo.embedding.append(n.toFloat());
        take.append(photo);
    }
    enrollPerson(userId, take);
}

void PeopleVM::enrollPerson(const QString &userId, const QVector<EnrollmentPhoto> &photos)
{
    if (!m_owner.m_faces || userId.isEmpty() || photos.isEmpty())
        return;
    QVector<EnrollmentPhoto> take = photos;
    if (take.size() > 5)
        take.resize(5);
    if (FaceSignature::compute(take).vectorCount() <= 0)
        return;
    for (const EnrollmentPhoto &photo : take) {
        if (photo.embedding.size() != kSfaceDim)
            continue;
        const QVector<float> unit = FaceSignature::l2Normalize(photo.embedding);
        if (FaceSignature::cosine(unit, unit) <= 0.f)
            continue;
        m_owner.m_faces->addGallery(userId, photo.embedding);
    }
    if (m_owner.m_findUserId == userId)
        findPerson(userId);
}

void PeopleVM::confirmMatch(const QString &faceId, const QString &userId)
{
    if (!m_owner.m_faces || faceId.isEmpty() || userId.isEmpty())
        return;
    m_owner.m_faces->addMatch(faceId, userId);
    for (const FaceRow &face : m_owner.m_faces->faces()) {
        if (face.id == faceId && !face.embedding.isEmpty()) {
            m_owner.m_faces->addGallery(userId, face.embedding);
            break;
        }
    }
}

void PeopleVM::findPerson(const QString &userId)
{
    m_owner.m_findUserId = userId;
    QVector<MemoryRowView> rows;
    if (m_owner.m_faces && m_owner.m_index && !userId.isEmpty()) {
        QSet<QString> captureIds;
        const QVector<FaceRow> allFaces = m_owner.m_faces->faces();
        for (const FaceMatchRow &match : m_owner.m_faces->matches()) {
            if (match.userId != userId)
                continue;
            for (const FaceRow &face : allFaces) {
                if (face.id == match.faceId)
                    captureIds.insert(face.captureId);
            }
        }
        const FaceSignature emptySig;
        for (const FaceRow &face : allFaces) {
            if (captureIds.contains(face.captureId) || face.embedding.size() != kSfaceDim)
                continue;
            if (m_owner.m_faces->bestCosine(face.embedding, emptySig, userId, QString())
                >= kSfaceCosineFloor) {
                captureIds.insert(face.captureId);
            }
        }
        for (const CaptureRecord &rec : m_owner.m_index->listVisible()) {
            if (!captureIds.contains(rec.id))
                continue;
            MemoryRowView row;
            row.id = rec.id;
            row.kind = rec.kind;
            row.source = rec.source;
            row.poster = m_owner.m_copy.posterUrlOf(rec);
            row.caption = rec.caption;
            row.dayDate = rec.dayDate;
            row.kindLabel = m_owner.m_copy.kindLabelOf(rec.kind);
            row.durationLine = m_owner.m_copy.durationLineOf(rec.durationMs, rec.kind);
            rows.append(row);
        }
    }
    m_owner.m_matches.setRows(rows);
    emit m_owner.matchesChanged();
}

void PeopleVM::clearFind()
{
    m_owner.m_findUserId.clear();
    m_owner.m_matches.setRows({});
    emit m_owner.matchesChanged();
}
