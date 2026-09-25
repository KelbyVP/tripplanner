#include "capture/AndroidPhotoPicker.h"

#include <QFileInfo>

QString importedFilenameFromDisplayName(const QString &displayName)
{
    const QString name = QFileInfo(displayName.trimmed()).fileName();
    if (name.isEmpty())
        return QStringLiteral("imported.jpg");
    return name;
}

#ifdef Q_OS_ANDROID
#include <QFile>
#include <QJniEnvironment>
#include <QJniObject>
#include <QtCore/private/qandroidextras_p.h>

namespace {

QString displayNameOf(const QJniObject &uri)
{
    QJniObject activity = QtAndroidPrivate::activity();
    if (!activity.isValid())
        return {};
    QJniObject resolver = activity.callObjectMethod(
        "getContentResolver", "()Landroid/content/ContentResolver;");
    if (!resolver.isValid())
        return {};
    QJniObject col = QJniObject::getStaticObjectField(
        "android/provider/OpenableColumns",
        "DISPLAY_NAME",
        "Ljava/lang/String;");
    if (!col.isValid())
        return {};
    QJniEnvironment env;
    jclass stringClass = env.findClass("java/lang/String");
    if (!stringClass)
        return {};
    jobjectArray projection = env->NewObjectArray(1, stringClass, col.object<jstring>());
    if (!projection)
        return {};
    QJniObject cursor = resolver.callObjectMethod(
        "query",
        "(Landroid/net/Uri;[Ljava/lang/String;Ljava/lang/String;[Ljava/lang/String;Ljava/lang/String;)Landroid/database/Cursor;",
        uri.object(),
        projection,
        nullptr,
        nullptr,
        nullptr);
    env->DeleteLocalRef(projection);
    if (env.checkAndClearExceptions() || !cursor.isValid())
        return {};
    QString name;
    if (cursor.callMethod<jboolean>("moveToFirst", "()Z")) {
        const jint idx = cursor.callMethod<jint>(
            "getColumnIndex", "(Ljava/lang/String;)I", col.object<jstring>());
        if (idx >= 0) {
            QJniObject value = cursor.callObjectMethod(
                "getString", "(I)Ljava/lang/String;", idx);
            if (value.isValid())
                name = value.toString();
        }
    }
    cursor.callMethod<void>("close", "()V");
    env.checkAndClearExceptions();
    return name;
}


QString mimeOf(const QJniObject &uri)
{
    QJniObject activity = QtAndroidPrivate::activity();
    if (!activity.isValid())
        return {};
    QJniObject resolver = activity.callObjectMethod(
        "getContentResolver", "()Landroid/content/ContentResolver;");
    if (!resolver.isValid())
        return {};
    QJniObject mime = resolver.callObjectMethod(
        "getType", "(Landroid/net/Uri;)Ljava/lang/String;", uri.object());
    if (!mime.isValid())
        return {};
    return mime.toString();
}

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
    photo.filename = importedFilenameFromDisplayName(displayNameOf(uri));
    photo.mime = mimeOf(uri);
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
    // Image + video (system gallery / photo picker). image/* alone hid videos.
    QJniObject mime = QJniObject::fromString(QStringLiteral("*/*"));
    intent.callObjectMethod("setType", "(Ljava/lang/String;)Landroid/content/Intent;",
                            mime.object<jstring>());
    QJniEnvironment env;
    jclass stringClass = env.findClass("java/lang/String");
    jobjectArray mimeTypes = env->NewObjectArray(
        2, stringClass,
        QJniObject::fromString(QStringLiteral("image/*")).object<jstring>());
    env->SetObjectArrayElement(
        mimeTypes, 1,
        QJniObject::fromString(QStringLiteral("video/*")).object<jstring>());
    QJniObject extraMime = QJniObject::fromString(QStringLiteral("android.intent.extra.MIME_TYPES"));
    intent.callObjectMethod(
        "putExtra",
        "(Ljava/lang/String;[Ljava/lang/String;)Landroid/content/Intent;",
        extraMime.object<jstring>(), mimeTypes);
    env->DeleteLocalRef(mimeTypes);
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
