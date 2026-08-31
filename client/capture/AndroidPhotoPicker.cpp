#include "capture/AndroidPhotoPicker.h"

#ifdef Q_OS_ANDROID
#include <QFile>
#include <QFileInfo>
#include <QJniObject>
#include <QtCore/private/qandroidextras_p.h>

namespace {

PickedPhoto readContentUri(const QJniObject &uri)
{
    PickedPhoto photo;
    if (!uri.isValid())
        return photo;
    const QString uriStr = uri.toString();
    QFile file(uriStr);
    if (!file.open(QIODevice::ReadOnly))
        return photo;
    photo.bytes = file.readAll();
    QJniObject seg = uri.callObjectMethod("getLastPathSegment", "()Ljava/lang/String;");
    QString name = seg.isValid() ? seg.toString() : QString();
    if (name.isEmpty() || !name.contains(QLatin1Char('.')))
        name = QStringLiteral("imported.jpg");
    photo.filename = QFileInfo(name).fileName();
    return photo;
}

QVector<PickedPhoto> photosFromIntent(const QJniObject &data)
{
    QVector<PickedPhoto> out;
    if (!data.isValid())
        return out;
    QJniObject clip = data.callObjectMethod("getClipData", "()Landroid/content/ClipData;");
    if (clip.isValid()) {
        const jint n = clip.callMethod<jint>("getItemCount");
        for (jint i = 0; i < n; ++i) {
            QJniObject item = clip.callObjectMethod(
                "getItemAt", "(I)Landroid/content/ClipData$Item;", i);
            if (!item.isValid())
                continue;
            QJniObject uri = item.callObjectMethod("getUri", "()Landroid/net/Uri;");
            const PickedPhoto photo = readContentUri(uri);
            if (!photo.bytes.isEmpty())
                out.append(photo);
        }
        return out;
    }
    QJniObject uri = data.callObjectMethod("getData", "()Landroid/net/Uri;");
    const PickedPhoto photo = readContentUri(uri);
    if (!photo.bytes.isEmpty())
        out.append(photo);
    return out;
}

} // namespace

QVector<PickedPhoto> AndroidPhotoPicker::pick()
{
    QJniObject action = QJniObject::fromString(
        QStringLiteral("android.provider.action.PICK_IMAGES"));
    QJniObject intent("android/content/Intent", "(Ljava/lang/String;)V",
                      action.object<jstring>());
    QJniObject mime = QJniObject::fromString(QStringLiteral("image/*"));
    intent.callObjectMethod("setType", "(Ljava/lang/String;)Landroid/content/Intent;",
                            mime.object<jstring>());
    QJniObject extraMax = QJniObject::fromString(
        QStringLiteral("android.provider.extra.PICK_IMAGES_MAX"));
    intent.callObjectMethod("putExtra", "(Ljava/lang/String;I)Landroid/content/Intent;",
                            extraMax.object<jstring>(), jint(10));
    QtAndroidPrivate::startActivity(
        intent, 0x1508, [this](int, int resultCode, const QJniObject &data) {
            QVector<PickedPhoto> photos;
            if (resultCode == -1)
                photos = photosFromIntent(data);
            if (m_deliver)
                m_deliver(photos);
        });
    return {};
}

#else

QVector<PickedPhoto> AndroidPhotoPicker::pick()
{
    return {};
}

#endif
