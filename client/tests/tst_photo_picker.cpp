// Brief 15 PR 8. System picker on Android, chosen folder on Windows.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include "JsonFileStore.h"
#include "capture/AndroidPhotoPicker.h"
#include "capture/FolderPhotoPicker.h"

namespace {

QByteArray readRepo(const QString &relative)
{
    QFile file(QDir(QStringLiteral(TP_REPO_ROOT)).filePath(relative));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return file.readAll();
}

QByteArray jpegNoExif()
{
    QByteArray jpeg;
    jpeg.append(char(0xFF));
    jpeg.append(char(0xD8));
    jpeg.append(char(0xFF));
    jpeg.append(char(0xD9));
    return jpeg;
}

} // namespace

class TstPhotoPicker : public QObject
{
    Q_OBJECT

private slots:
    void folderAndAndroidPickersAreOwnTranslationUnits();
    void androidPickerLaunchesSystemPhotoPicker();
    void displayNameBecomesImportFilename();
    void folderPickerReadsChosenFolder();
    void folderPickerSelectFolderAndCancel();
    void folderPickerSetPathsIsOneShot();
    void androidPickerEmptyOffAndroid();
    void missingFolderPicksNothing();
    void emptyFilePicksNothing();
    void missingPathPicksNothing();
    void appMainInjectsFolderPickerOnWindows();
};

void TstPhotoPicker::folderAndAndroidPickersAreOwnTranslationUnits()
{
    const QByteArray client = readRepo(QStringLiteral("client/CMakeLists.txt"));
    QVERIFY2(client.contains("capture/FolderPhotoPicker.cpp"),
             "FolderPhotoPicker is its own translation unit");
    QVERIFY2(client.contains("capture/AndroidPhotoPicker.cpp"),
             "AndroidPhotoPicker is its own translation unit");
    QVERIFY2(QFileInfo::exists(QDir(QStringLiteral(TP_REPO_ROOT))
                                   .filePath(QStringLiteral("client/capture/FolderPhotoPicker.cpp"))),
             "FolderPhotoPicker.cpp missing");
    QVERIFY2(QFileInfo::exists(QDir(QStringLiteral(TP_REPO_ROOT))
                                   .filePath(QStringLiteral("client/capture/AndroidPhotoPicker.cpp"))),
             "AndroidPhotoPicker.cpp missing");
}

void TstPhotoPicker::androidPickerLaunchesSystemPhotoPicker()
{
    const QByteArray android = readRepo(QStringLiteral("client/capture/AndroidPhotoPicker.cpp"));
    QVERIFY2(android.contains("Q_OS_ANDROID"),
             "Android picker may be #ifdef Q_OS_ANDROID");
    QVERIFY2(android.contains("android.provider.action.PICK_IMAGES"),
             "Android pick must launch the system photo picker");
    QVERIFY2(android.contains("image/*") && android.contains("video/*"),
             "Android pick must allow image/* and video/* (gallery Add photos)");
    QVERIFY2(android.contains("android.intent.extra.MIME_TYPES"),
             "Android pick must pass EXTRA_MIME_TYPES for image+video");
    QVERIFY2(android.contains("getType"),
             "Android pick must query ContentResolver.getType for video MIME");
    QVERIFY2(android.contains("startActivity"),
             "Android pick must start the picker activity");
    QVERIFY2(!android.contains("QEventLoop"), "no QEventLoop under client/");
    QVERIFY2(android.contains("OpenableColumns"),
             "query OpenableColumns on the content URI");
    QVERIFY2(android.contains("DISPLAY_NAME"),
             "filename from OpenableColumns.DISPLAY_NAME");
    QVERIFY2(!android.contains("getLastPathSegment"),
             "do not use last path segment as import_filename");
}

void TstPhotoPicker::displayNameBecomesImportFilename()
{
    QCOMPARE(importedFilenameFromDisplayName(QString()),
             QStringLiteral("imported.jpg"));
    QCOMPARE(importedFilenameFromDisplayName(QStringLiteral("   ")),
             QStringLiteral("imported.jpg"));
    QCOMPARE(importedFilenameFromDisplayName(QStringLiteral("IMG_0001.jpg")),
             QStringLiteral("IMG_0001.jpg"));
    QCOMPARE(importedFilenameFromDisplayName(QStringLiteral("/dcim/IMG_0001.jpg")),
             QStringLiteral("IMG_0001.jpg"));
}

void TstPhotoPicker::folderPickerReadsChosenFolder()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString folder = tmp.path();
    const QByteArray one = jpegNoExif();
    QVERIFY(JsonFileStore::writeBytes(QDir(folder).filePath(QStringLiteral("one.jpg")), one));
    FolderPhotoPicker picker;
    picker.setFolder(folder);
    const QVector<PickedPhoto> photos = picker.pick();
    QCOMPARE(photos.size(), 1);
    QCOMPARE(photos.at(0).bytes, one);
    QCOMPARE(photos.at(0).filename, QStringLiteral("one.jpg"));
}

void TstPhotoPicker::folderPickerSelectFolderAndCancel()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString folder = tmp.path();
    QVERIFY(JsonFileStore::writeBytes(QDir(folder).filePath(QStringLiteral("one.jpg")),
                                      jpegNoExif()));
    FolderPhotoPicker viaSelect;
    viaSelect.setSelectFolder([&folder]() { return folder; });
    QCOMPARE(viaSelect.pick().size(), 1);
    FolderPhotoPicker cancelled;
    cancelled.setSelectFolder([]() { return QString(); });
    QVERIFY(cancelled.pick().isEmpty());
}

void TstPhotoPicker::folderPickerSetPathsIsOneShot()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path = QDir(tmp.path()).filePath(QStringLiteral("one.jpg"));
    QVERIFY(JsonFileStore::writeBytes(path, jpegNoExif()));
    FolderPhotoPicker viaPaths;
    viaPaths.setPaths({path});
    QCOMPARE(viaPaths.pick().size(), 1);
    QVERIFY(viaPaths.pick().isEmpty());
}

void TstPhotoPicker::androidPickerEmptyOffAndroid()
{
    AndroidPhotoPicker androidPicker;
#ifndef Q_OS_ANDROID
    QVERIFY(androidPicker.pick().isEmpty());
#endif
}

void TstPhotoPicker::missingFolderPicksNothing()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FolderPhotoPicker missing;
    missing.setFolder(QDir(tmp.path()).filePath(QStringLiteral("no-such-folder")));
    QVERIFY(missing.pick().isEmpty());
}

void TstPhotoPicker::emptyFilePicksNothing()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString emptyName = QDir(tmp.path()).filePath(QStringLiteral("empty.jpg"));
    QFile emptyFile(emptyName);
    QVERIFY(emptyFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
    emptyFile.close();
    FolderPhotoPicker emptyPick;
    emptyPick.setPaths({emptyName});
    QVERIFY(emptyPick.pick().isEmpty());
}

void TstPhotoPicker::missingPathPicksNothing()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FolderPhotoPicker folder;
    folder.setPaths({QDir(tmp.path()).filePath(QStringLiteral("missing.jpg"))});
    QVERIFY(folder.pick().isEmpty());
}

void TstPhotoPicker::appMainInjectsFolderPickerOnWindows()
{
    const QByteArray main = readRepo(QStringLiteral("app/main.cpp"));
    QVERIFY2(main.contains("FolderPhotoPicker"),
             "app/main.cpp injects FolderPhotoPicker on Windows");
}

QTEST_MAIN(TstPhotoPicker)
#include "tst_photo_picker.moc"
