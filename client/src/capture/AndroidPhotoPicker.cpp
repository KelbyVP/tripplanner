#include "AndroidPhotoPicker.h"

#include <QFileInfo>
#include <QTimer>

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#include <QtCore/private/qandroidextras_p.h>
#endif

#ifdef Q_OS_ANDROID
namespace {

const int kPickRequest = 0x54504943;

QByteArray readAllStream(const QJniObject &stream)
{
    if (!stream.isValid())
        return {};
    QByteArray out;
    QJniEnvironment env;
    const jbyteArray buf = env->NewByteArray(8192);
    if (!buf)
        return {};
    while (true) {
        const jint n = stream.callMethod<jint>("read", "([B)I", buf);
        if (n <= 0)
            break;
        out.resize(out.size() + int(n));
        env->GetByteArrayRegion(buf, 0, n,
                                reinterpret_cast<jbyte *>(out.data() + out.size() - n));
    }
    stream.callMethod<void>("close");
    env->DeleteLocalRef(buf);
    return out;
}

QString queryDisplayName(const QJniObject &resolver, const QJniObject &uri)
{
    if (!resolver.isValid() || !uri.isValid())
        return {};
    QJniEnvironment env;
    const jclass stringClass = env->FindClass("java/lang/String");
    const jobjectArray cols = env->NewObjectArray(1, stringClass, nullptr);
    const QJniObject col = QJniObject::fromString(QStringLiteral("_display_name"));
    env->SetObjectArrayElement(cols, 0, col.object<jstring>());
    const QJniObject cursor = resolver.callObjectMethod(
        "query",
        "(Landroid/net/Uri;[Ljava/lang/String;Ljava/lang/String;[Ljava/lang/String;Ljava/lang/String;)Landroid/database/Cursor;",
        uri.object(), cols, nullptr, nullptr, nullptr);
    env->DeleteLocalRef(cols);
    if (!cursor.isValid())
        return {};
    QString name;
    if (cursor.callMethod<jboolean>("moveToFirst"))
        name = cursor.callObjectMethod("getString", "(I)Ljava/lang/String;", jint(0)).toString();
    cursor.callMethod<void>("close");
    return name;
}

PickedMedia readUri(const QJniObject &activity, const QJniObject &uri)
{
    PickedMedia item;
    if (!activity.isValid() || !uri.isValid())
        return item;
    const QJniObject resolver =
        activity.callObjectMethod("getContentResolver", "()Landroid/content/ContentResolver;");
    const QJniObject stream = resolver.callObjectMethod(
        "openInputStream", "(Landroid/net/Uri;)Ljava/io/InputStream;", uri.object());
    item.bytes = readAllStream(stream);
    item.filename = queryDisplayName(resolver, uri);
    if (item.filename.isEmpty())
        item.filename = uri.callObjectMethod("getLastPathSegment", "()Ljava/lang/String;").toString();
    item.filename = QFileInfo(item.filename).fileName();
    item.mime = resolver.callObjectMethod("getType", "(Landroid/net/Uri;)Ljava/lang/String;",
                                          uri.object())
                    .toString();
    if (item.mime.isEmpty())
        item.mime = QStringLiteral("image/jpeg");
    return item;
}

class PickReceiver final : public QAndroidActivityResultReceiver
{
public:
    AndroidPhotoPicker *owner{nullptr};

    void handleActivityResult(int receiverRequestCode, int resultCode,
                              const QJniObject &data) override
    {
        if (!owner || receiverRequestCode != kPickRequest)
            return;
        const jint ok = QJniObject::getStaticField<jint>("android/app/Activity", "RESULT_OK");
        if (resultCode != ok || !data.isValid()) {
            owner->completeCancelled();
            return;
        }
        const QJniObject activity = QNativeInterface::QAndroidApplication::context();
        QVector<PickedMedia> items;
        const QJniObject clip =
            data.callObjectMethod("getClipData", "()Landroid/content/ClipData;");
        if (clip.isValid()) {
            const int n = clip.callMethod<jint>("getItemCount");
            for (int i = 0; i < n; ++i) {
                const QJniObject clipItem =
                    clip.callObjectMethod("getItemAt", "(I)Landroid/content/ClipData$Item;", i);
                const QJniObject uri =
                    clipItem.callObjectMethod("getUri", "()Landroid/net/Uri;");
                const PickedMedia media = readUri(activity, uri);
                if (!media.bytes.isEmpty())
                    items.append(media);
            }
        } else {
            const QJniObject uri = data.callObjectMethod("getData", "()Landroid/net/Uri;");
            const PickedMedia media = readUri(activity, uri);
            if (!media.bytes.isEmpty())
                items.append(media);
        }
        owner->completeWith(items);
    }
};

PickReceiver &receiver()
{
    static PickReceiver instance;
    return instance;
}

} // namespace
#endif

AndroidPhotoPicker::AndroidPhotoPicker(QObject *parent)
    : PhotoPicker(parent)
{
}

void AndroidPhotoPicker::requestPick()
{
#ifdef Q_OS_ANDROID
    QJniObject action = QJniObject::getStaticObjectField(
        "android/provider/MediaStore", "ACTION_PICK_IMAGES", "Ljava/lang/String;");
    if (!action.isValid()) {
        QTimer::singleShot(0, this, [this]() { emit pickCancelled(); });
        return;
    }
    QJniObject intent("android/content/Intent", "(Ljava/lang/String;)V",
                      action.object<jstring>());
    QJniObject extra = QJniObject::getStaticObjectField(
        "android/provider/MediaStore", "EXTRA_PICK_IMAGES_MAX", "Ljava/lang/String;");
    if (extra.isValid()) {
        intent.callObjectMethod("putExtra", "(Ljava/lang/String;I)Landroid/content/Intent;",
                                extra.object<jstring>(), jint(20));
    }
    receiver().owner = this;
    QtAndroidPrivate::startActivity(intent, kPickRequest, &receiver());
#else
    QTimer::singleShot(0, this, [this]() { emit pickCancelled(); });
#endif
}

void AndroidPhotoPicker::completeWith(const QVector<PickedMedia> &items)
{
    if (items.isEmpty())
        emit pickCancelled();
    else
        emit picked(items);
}

void AndroidPhotoPicker::completeCancelled()
{
    emit pickCancelled();
}
