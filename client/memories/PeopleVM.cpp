#include "memories/PeopleVM.h"
#include "memories/MemoriesViewModel.h"
#include "faces/FaceModelSpec.h"
#include "faces/FaceSignature.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QVariantMap>

namespace {

constexpr int kMaxCandidateSelection = 5;
constexpr float kFallbackByteCosineFloor = 0.85f;

bool captureMatchesSearchScope(const CaptureRecord &rec, const QString &scopeName)
{
    const QString s = scopeName.trimmed();
    if (s.isEmpty())
        return true;
    if (s == QLatin1String("personal"))
        return rec.scopeKind.isEmpty() || rec.scopeKind == QLatin1String("personal");
    if (s == QLatin1String("couple"))
        return rec.scopeKind == QLatin1String("couple");
    if (s == QLatin1String("trip")) {
        return rec.scopeKind == QLatin1String("trip")
            || rec.scopeKind == QLatin1String("group");
    }
    if (!rec.scopeId.isEmpty())
        return rec.scopeId == s;
    return true;
}

QByteArray readCaptureBytesForEmbedding(const CaptureRecord &rec, const CaptureIndex *index)
{
    if (index && !index->mediaRoot().isEmpty()) {
        const QString rel = rec.kind == QLatin1String("video") ? rec.poster : rec.path;
        if (!rel.isEmpty()) {
            QFile file(QDir(index->mediaRoot()).filePath(rel));
            if (file.open(QIODevice::ReadOnly)) {
                const QByteArray diskBytes = file.readAll();
                if (!diskBytes.isEmpty())
                    return diskBytes;
            }
        }
    }
    if (!rec.sha256.trimmed().isEmpty())
        return rec.sha256.trimmed().toUtf8();
    return rec.id.toUtf8();
}

QVector<float> byteFeatureVector(const QByteArray &bytes)
{
    QVector<float> vec(kSfaceDim, 0.f);
    if (bytes.isEmpty())
        return vec;

    const QByteArray digest = QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
    for (int i = 0; i < digest.size(); ++i) {
        const uchar b = static_cast<uchar>(digest.at(i));
        vec[(i * 4) % kSfaceDim] += (float(int(b) - 128) / 128.0f) * 2.0f;
        vec[(i * 4 + 1) % kSfaceDim] += (float(int(b & 0x0F) - 8) / 8.0f);
        vec[(i * 4 + 2) % kSfaceDim] += (float(int((b >> 4) & 0x0F) - 8) / 8.0f);
    }

    const int limit = qMin<int>(bytes.size(), 65536);
    uchar prev = 0;
    for (int i = 0; i < limit; ++i) {
        const uchar curr = static_cast<uchar>(bytes.at(i));
        const int binA = int(curr) % 64;
        const int binB = 64 + int(((unsigned(prev) * 31u) ^ unsigned(curr)) % 64u);
        vec[binA] += 0.05f;
        vec[binB] += 0.05f;
        prev = curr;
    }

    return FaceSignature::l2Normalize(vec);
}

} // namespace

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

QAbstractItemModel *PeopleVM::enrollCandidates() const
{
    return const_cast<MemoryListModel *>(&m_owner.m_enrollCandidates);
}

QString PeopleVM::noMatchLine() const
{
    if (m_owner.m_findUserId.isEmpty())
        return {};
    return m_owner.m_matches.rowCount() == 0 ? QStringLiteral("Nobody matched.") : QString();
}

void PeopleVM::rebuildCandidates()
{
    QVector<MemoryRowView> rows;
    QSet<QString> stillValid;
    if (m_owner.m_index) {
        for (const CaptureRecord &rec : m_owner.m_index->listVisible()) {
            if (rec.kind != QLatin1String("photo") && rec.kind != QLatin1String("video"))
                continue;
            stillValid.insert(rec.id);
            MemoryRowView row;
            row.id = rec.id;
            row.kind = rec.kind;
            row.source = rec.source;
            row.fileUrl = m_owner.m_copy.fileUrlOf(rec);
            row.poster = rec.kind == QLatin1String("photo")
                ? row.fileUrl
                : m_owner.m_copy.posterUrlOf(rec);
            row.caption = rec.caption.isEmpty() ? rec.id : rec.caption;
            row.dayDate = rec.dayDate;
            row.kindLabel = m_owner.m_copy.kindLabelOf(rec.kind);
            row.preselected = m_selectedEnrollIds.contains(rec.id);
            rows.append(row);
        }
    }
    for (int i = m_selectedEnrollIds.size() - 1; i >= 0; --i) {
        if (!stillValid.contains(m_selectedEnrollIds.at(i)))
            m_selectedEnrollIds.removeAt(i);
    }
    m_owner.m_enrollCandidates.setRows(rows);
    emit m_owner.enrollCandidatesChanged();
}

void PeopleVM::toggleEnrollCandidate(const QString &captureId)
{
    const QString cid = captureId.trimmed();
    if (cid.isEmpty())
        return;
    if (m_selectedEnrollIds.contains(cid)) {
        m_selectedEnrollIds.removeAll(cid);
    } else {
        if (m_selectedEnrollIds.size() >= kMaxCandidateSelection)
            return;
        m_selectedEnrollIds.append(cid);
    }
    m_enrollStatusLine = m_selectedEnrollIds.isEmpty()
        ? QString()
        : (QString::number(m_selectedEnrollIds.size()) + QStringLiteral(" selected"));
    rebuildCandidates();
}

bool PeopleVM::enrollPersonFromCaptures(const QString &personId, const QStringList &captureIds)
{
    const QString cleanPerson = personId.trimmed();
    if (cleanPerson.isEmpty() || !m_owner.m_index || captureIds.isEmpty())
        return false;

    QVector<EnrollmentPhoto> enrolled;
    QVector<QVector<float>> fallbackVectors;
    QSet<QString> seen;

    for (const QString &rawId : captureIds) {
        if (enrolled.size() >= kMaxCandidateSelection)
            break;
        const QString cid = rawId.trimmed();
        if (cid.isEmpty() || seen.contains(cid))
            continue;
        const CaptureRecord rec = m_owner.m_index->get(cid);
        if (rec.id.isEmpty() || rec.reviewState == QLatin1String("trash"))
            continue;
        seen.insert(rec.id);

        const QByteArray bytes = readCaptureBytesForEmbedding(rec, m_owner.m_index);
        QVector<float> chosenVec;
        bool fromFaceBackend = false;

        if (m_owner.m_faces) {
            if (!m_owner.m_faces->knowsCapture(rec.id) && !bytes.isEmpty())
                m_owner.m_faces->indexIdle(bytes, rec.id);
            for (const FaceRow &face : m_owner.m_faces->faces()) {
                if (face.captureId == rec.id && face.embedding.size() == kSfaceDim) {
                    const QVector<float> unit = FaceSignature::l2Normalize(face.embedding);
                    if (FaceSignature::cosine(unit, unit) > 0.f) {
                        chosenVec = unit;
                        fromFaceBackend = true;
                        break;
                    }
                }
            }
        }

        if (!fromFaceBackend) {
            chosenVec = byteFeatureVector(bytes);
            if (chosenVec.size() == kSfaceDim && FaceSignature::cosine(chosenVec, chosenVec) > 0.f)
                fallbackVectors.append(chosenVec);
        }

        if (chosenVec.size() == kSfaceDim && FaceSignature::cosine(chosenVec, chosenVec) > 0.f) {
            EnrollmentPhoto ep;
            ep.model = QStringLiteral("sface");
            ep.embedding = chosenVec;
            enrolled.append(ep);
        }
    }

    if (enrolled.isEmpty())
        return false;

    if (!fallbackVectors.isEmpty())
        m_fallbackGallery.insert(cleanPerson, fallbackVectors);

    if (m_owner.m_faces)
        enrollPerson(cleanPerson, enrolled);

    m_selectedEnrollIds.clear();
    m_enrollStatusLine = QStringLiteral("Enrolled ") + cleanPerson;
    rebuildCandidates();
    findPerson(cleanPerson);
    return true;
}

bool PeopleVM::enrollSelectedCaptures(const QString &personId)
{
    return enrollPersonFromCaptures(personId, m_selectedEnrollIds);
}

void PeopleVM::setScope(const QString &scopeId)
{
    m_owner.m_scopeName = scopeId;
    emit m_owner.scopeChanged();
    emit m_owner.driveChanged();
    emit m_owner.purgeChanged();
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

void PeopleVM::confirmPersonMatch(const QString &captureId,
                                  const QString &faceId,
                                  const QString &userId)
{
    const QString cleanUser = userId.trimmed().isEmpty() ? m_owner.m_findUserId : userId.trimmed();
    if (cleanUser.isEmpty())
        return;
    if (!faceId.trimmed().isEmpty())
        confirmMatch(faceId.trimmed(), cleanUser);
    if (!captureId.trimmed().isEmpty())
        m_confirmedCaptures[cleanUser].insert(captureId.trimmed());
    m_enrollStatusLine = QStringLiteral("Confirmed ") + cleanUser;
    emit m_owner.enrollCandidatesChanged();
}

void PeopleVM::findPerson(const QString &userId)
{
    m_owner.m_findUserId = userId.trimmed();
    QVector<MemoryRowView> rows;
    if (m_owner.m_index && !m_owner.m_findUserId.isEmpty()) {
        QSet<QString> captureIds = m_confirmedCaptures.value(m_owner.m_findUserId);
        QHash<QString, QString> faceIdByCapture;
        QSet<QString> indexedFaceCaptures;

        if (m_owner.m_faces) {
            const QVector<FaceRow> allFaces = m_owner.m_faces->faces();
            for (const FaceRow &face : allFaces) {
                indexedFaceCaptures.insert(face.captureId);
                if (!faceIdByCapture.contains(face.captureId))
                    faceIdByCapture.insert(face.captureId, face.id);
            }
            for (const FaceMatchRow &match : m_owner.m_faces->matches()) {
                if (match.userId != m_owner.m_findUserId)
                    continue;
                for (const FaceRow &face : allFaces) {
                    if (face.id == match.faceId) {
                        captureIds.insert(face.captureId);
                        faceIdByCapture.insert(face.captureId, face.id);
                    }
                }
            }
            const FaceSignature emptySig;
            for (const FaceRow &face : allFaces) {
                if (captureIds.contains(face.captureId) || face.embedding.size() != kSfaceDim)
                    continue;
                if (m_owner.m_faces->bestCosine(face.embedding, emptySig,
                                                m_owner.m_findUserId, QString())
                    >= kSfaceCosineFloor) {
                    captureIds.insert(face.captureId);
                    faceIdByCapture.insert(face.captureId, face.id);
                }
            }
        }

        const QVector<QVector<float>> fallbackVecs = m_fallbackGallery.value(m_owner.m_findUserId);
        for (const CaptureRecord &rec : m_owner.m_index->listVisible()) {
            if (!captureMatchesSearchScope(rec, m_owner.m_scopeName))
                continue;

            bool matched = captureIds.contains(rec.id);
            if (!matched && !fallbackVecs.isEmpty() && !indexedFaceCaptures.contains(rec.id)
                && (rec.kind == QLatin1String("photo") || rec.kind == QLatin1String("video"))) {
                const QVector<float> probe =
                    byteFeatureVector(readCaptureBytesForEmbedding(rec, m_owner.m_index));
                for (const QVector<float> &ref : fallbackVecs) {
                    if (FaceSignature::cosine(probe, ref) >= kFallbackByteCosineFloor) {
                        matched = true;
                        break;
                    }
                }
            }
            if (!matched)
                continue;

            MemoryRowView row;
            row.id = rec.id;
            row.kind = rec.kind;
            row.source = rec.source;
            row.fileUrl = m_owner.m_copy.fileUrlOf(rec);
            row.poster = rec.kind == QLatin1String("photo")
                ? row.fileUrl
                : m_owner.m_copy.posterUrlOf(rec);
            row.caption = rec.caption;
            row.dayDate = rec.dayDate;
            row.kindLabel = m_owner.m_copy.kindLabelOf(rec.kind);
            row.durationLine = m_owner.m_copy.durationLineOf(rec.durationMs, rec.kind);
            row.groupId = faceIdByCapture.value(rec.id);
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
