#include "capture/AndroidLibraryScanner.h"

#ifdef Q_OS_ANDROID
#include <QBuffer>
#include <QDateTime>
#include <QFile>
#include <QImage>
#include <QJniEnvironment>
#include <QJniObject>
#include <QStringList>
#include <QTimeZone>
#include <QtCore/private/qandroidextras_p.h>
#endif

#ifdef Q_OS_ANDROID

namespace {

int g_prompts = 0;

bool permissionGranted(const QString &perm)
{
    auto future = QtAndroidPrivate::checkPermission(perm);
    future.waitForFinished();
    return future.result() == QtAndroidPrivate::Authorized;
}

QByteArray thumbnailJpeg(const QByteArray &bytes)
{
    QImage img = QImage::fromData(bytes);
    if (img.isNull())
        return {};
    if (img.width() > 64 || img.height() > 64)
        img = img.scaled(64, 64, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QByteArray out;
    QBuffer buf(&out);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "JPEG", 70);
    return out;
}

QJniObject stringArray(QJniEnvironment &env, const QStringList &cols)
{
    jclass stringClass = env.findClass("java/lang/String");
    if (!stringClass)
        return {};
    jobjectArray arr = env->NewObjectArray(cols.size(), stringClass, nullptr);
    if (!arr)
        return {};
    for (int i = 0; i < cols.size(); ++i) {
        QJniObject s = QJniObject::fromString(cols.at(i));
        env->SetObjectArrayElement(arr, i, s.object<jstring>());
    }
    return QJniObject(arr);
}

QString cursorString(const QJniObject &cursor, const QString &col)
{
    QJniObject name = QJniObject::fromString(col);
    const jint idx = cursor.callMethod<jint>(
        "getColumnIndex", "(Ljava/lang/String;)I", name.object<jstring>());
    if (idx < 0)
        return {};
    QJniObject value = cursor.callObjectMethod(
        "getString", "(I)Ljava/lang/String;", idx);
    return value.isValid() ? value.toString() : QString();
}

qint64 cursorLong(const QJniObject &cursor, const QString &col)
{
    QJniObject name = QJniObject::fromString(col);
    const jint idx = cursor.callMethod<jint>(
        "getColumnIndex", "(Ljava/lang/String;)I", name.object<jstring>());
    if (idx < 0)
        return 0;
    return cursor.callMethod<jlong>("getLong", "(I)J", idx);
}

void appendCollection(QVector<LibraryItem> *out, const QJniObject &resolver,
                      const QJniObject &collection, bool video)
{
    if (!resolver.isValid() || !collection.isValid() || !out)
        return;
    QJniEnvironment env;
    const QStringList cols = {
        QStringLiteral("_id"),
        QStringLiteral("_display_name"),
        QStringLiteral("mime_type"),
        QStringLiteral("_size"),
        QStringLiteral("date_added"),
        QStringLiteral("date_modified"),
        QStringLiteral("datetaken"),
        QStringLiteral("relative_path"),
        QStringLiteral("generation_added"),
        QStringLiteral("is_pending"),
    };
    QJniObject projection = stringArray(env, cols);
    if (!projection.isValid())
        return;
    QJniObject cursor = resolver.callObjectMethod(
        "query",
        "(Landroid/net/Uri;[Ljava/lang/String;Ljava/lang/String;[Ljava/lang/String;Ljava/lang/String;)Landroid/database/Cursor;",
        collection.object(),
        projection.object<jobjectArray>(),
        nullptr,
        nullptr,
        nullptr);
    if (env.checkAndClearExceptions() || !cursor.isValid())
        return;
    while (cursor.callMethod<jboolean>("moveToNext", "()Z")) {
        if (cursorLong(cursor, QStringLiteral("is_pending")) != 0)
            continue;
        const qint64 id = cursorLong(cursor, QStringLiteral("_id"));
        QJniObject itemUri = QJniObject::callStaticObjectMethod(
            "android/content/ContentUris",
            "withAppendedId",
            "(Landroid/net/Uri;J)Landroid/net/Uri;",
            collection.object(),
            jlong(id));
        if (!itemUri.isValid())
            continue;
        LibraryItem item;
        item.key = itemUri.toString();
        item.filename = cursorString(cursor, QStringLiteral("_display_name"));
        item.mime = cursorString(cursor, QStringLiteral("mime_type"));
        item.kind = video ? QStringLiteral("video") : QStringLiteral("photo");
        item.isVideo = video;
        item.bytesSize = cursorLong(cursor, QStringLiteral("_size"));
        item.generationAdded = cursorLong(cursor, QStringLiteral("generation_added"));
        const qint64 addedSec = cursorLong(cursor, QStringLiteral("date_added"));
        item.dateAddedMs = addedSec > 100000000000LL ? addedSec : addedSec * 1000;
        item.dateTakenMs = cursorLong(cursor, QStringLiteral("datetaken"));
        const qint64 modifiedSec = cursorLong(cursor, QStringLiteral("date_modified"));
        const qint64 modifiedMs =
            modifiedSec > 100000000000LL ? modifiedSec : modifiedSec * 1000;
        if (modifiedMs > 0)
            item.mtime = QDateTime::fromMSecsSinceEpoch(modifiedMs, QTimeZone::UTC);
        item.relativePath = cursorString(cursor, QStringLiteral("relative_path"));
        if (item.relativePath.isEmpty())
            item.relativePath = item.filename;
        QFile file(item.key);
        if (file.open(QIODevice::ReadOnly))
            item.bytes = file.readAll();
        if (!video)
            item.thumbnail = thumbnailJpeg(item.bytes);
        out->append(item);
    }
    cursor.callMethod<void>("close", "()V");
    env.checkAndClearExceptions();
}

} // namespace

LibraryAccess AndroidLibraryScanner::access() const
{
    const bool images =
        permissionGranted(QStringLiteral("android.permission.READ_MEDIA_IMAGES"));
    const bool video =
        permissionGranted(QStringLiteral("android.permission.READ_MEDIA_VIDEO"));
    const bool visual = permissionGranted(
        QStringLiteral("android.permission.READ_MEDIA_VISUAL_USER_SELECTED"));
    const bool legacy =
        permissionGranted(QStringLiteral("android.permission.READ_EXTERNAL_STORAGE"));
    return resolveLibraryAccess(images, video, visual, legacy);
}

bool AndroidLibraryScanner::requestAccess()
{
    ++g_prompts;
    auto images = QtAndroidPrivate::requestPermission(
        QStringLiteral("android.permission.READ_MEDIA_IMAGES"));
    images.waitForFinished();
    auto video = QtAndroidPrivate::requestPermission(
        QStringLiteral("android.permission.READ_MEDIA_VIDEO"));
    video.waitForFinished();
    return access() == LibraryAccess::Full || access() == LibraryAccess::Legacy;
}

int AndroidLibraryScanner::promptCount() const
{
    return g_prompts;
}

QString AndroidLibraryScanner::mediaStoreVersion() const
{
    QJniObject ctx = QtAndroidPrivate::context();
    if (!ctx.isValid())
        return {};
    QJniObject ver = QJniObject::callStaticObjectMethod(
        "android/provider/MediaStore",
        "getVersion",
        "(Landroid/content/Context;)Ljava/lang/String;",
        ctx.object());
    return ver.isValid() ? ver.toString() : QString();
}

int AndroidLibraryScanner::apiLevel() const
{
    return QJniObject::getStaticField<jint>("android/os/Build$VERSION", "SDK_INT");
}

QVector<LibraryItem> AndroidLibraryScanner::enumerate() const
{
    QVector<LibraryItem> out;
    QJniObject activity = QtAndroidPrivate::activity();
    if (!activity.isValid())
        return out;
    QJniObject resolver = activity.callObjectMethod(
        "getContentResolver", "()Landroid/content/ContentResolver;");
    if (!resolver.isValid())
        return out;
    QJniObject images = QJniObject::getStaticObjectField(
        "android/provider/MediaStore$Images$Media",
        "EXTERNAL_CONTENT_URI",
        "Landroid/net/Uri;");
    QJniObject video = QJniObject::getStaticObjectField(
        "android/provider/MediaStore$Video$Media",
        "EXTERNAL_CONTENT_URI",
        "Landroid/net/Uri;");
    appendCollection(&out, resolver, images, false);
    appendCollection(&out, resolver, video, true);
    return out;
}

#else

LibraryAccess AndroidLibraryScanner::access() const
{
    return LibraryAccess::Denied;
}

bool AndroidLibraryScanner::requestAccess()
{
    return false;
}

int AndroidLibraryScanner::promptCount() const
{
    return 0;
}

QString AndroidLibraryScanner::mediaStoreVersion() const
{
    return {};
}

int AndroidLibraryScanner::apiLevel() const
{
    return 0;
}

QVector<LibraryItem> AndroidLibraryScanner::enumerate() const
{
    return {};
}

#endif
