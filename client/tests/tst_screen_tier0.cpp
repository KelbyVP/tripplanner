// Brief 19 PR 3. Tier 0: the metadata screenshot rule and the OCEC eye reuse
// (K6). Both seams get expected, edge and error cases (K12), and the K7 gate -
// Tier 0 names a reason but never makes the app ready and never proposes - is
// asserted twice over, once clean and once dirty.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QBuffer>
#include <QByteArray>
#include <QImage>
#include <QString>
#include <QVector>

#include "capture/EyeState.h"
#include "fake/FakeEyeClassifier.h"
#include "fake/FakeFaceBackend.h"
#include "screening/MetadataScreenRule.h"
#include "screening/NullScreenBackend.h"
#include "screening/ScreeningService.h"
#include "screening/Tier0Screen.h"

namespace {

/// The nine screens the rule table names, plus the two desktop grabs. The test
/// carries its own copy on purpose: a silent edit to the production table then
/// fails here instead of quietly widening what the app calls a screenshot.
const int kScreens[][2] = {
    {750, 1334},   {828, 1792},   {1080, 1920}, {1080, 2400}, {1125, 2436},
    {1170, 2532},  {1179, 2556},  {1242, 2688}, {1284, 2778}, {1290, 2796},
    {1440, 2560},  {1440, 3120},  {1620, 2160}, {1668, 2388}, {2048, 2732},
    {2160, 3840},
};

void put16le(QByteArray &out, quint16 v)
{
    out.append(char(v & 0xFF));
    out.append(char((v >> 8) & 0xFF));
}

void put32le(QByteArray &out, quint32 v)
{
    out.append(char(v & 0xFF));
    out.append(char((v >> 8) & 0xFF));
    out.append(char((v >> 16) & 0xFF));
    out.append(char((v >> 24) & 0xFF));
}

void put16be(QByteArray &out, quint16 v)
{
    out.append(char((v >> 8) & 0xFF));
    out.append(char(v & 0xFF));
}

QByteArray asciiZ(const QString &text)
{
    QByteArray bytes = text.toUtf8();
    bytes.append('\0');
    return bytes;
}

/// A JPEG carrying nothing but IFD0 Make and Model. Enough to prove the rule
/// reads a real camera stamp through the one EXIF reader.
QByteArray jpegWithCamera(const QString &make, const QString &model)
{
    const QByteArray makeZ = asciiZ(make);
    const QByteArray modelZ = asciiZ(model);
    const quint32 ifd0 = 8;
    const quint32 ifd0Size = 2 + 2 * 12 + 4;
    const quint32 makeOff = ifd0 + ifd0Size;
    const quint32 modelOff = makeOff + quint32(makeZ.size());

    QByteArray tiff;
    tiff.append("II");
    put16le(tiff, 42);
    put32le(tiff, ifd0);
    put16le(tiff, 2);
    put16le(tiff, 0x010F);
    put16le(tiff, 2);
    put32le(tiff, quint32(makeZ.size()));
    put32le(tiff, makeOff);
    put16le(tiff, 0x0110);
    put16le(tiff, 2);
    put32le(tiff, quint32(modelZ.size()));
    put32le(tiff, modelOff);
    put32le(tiff, 0);
    tiff.append(makeZ);
    tiff.append(modelZ);

    QByteArray payload("Exif");
    payload.append('\0');
    payload.append('\0');
    payload.append(tiff);

    QByteArray jpeg;
    jpeg.append(char(0xFF));
    jpeg.append(char(0xD8));
    jpeg.append(char(0xFF));
    jpeg.append(char(0xE1));
    put16be(jpeg, quint16(payload.size() + 2));
    jpeg.append(payload);
    jpeg.append(char(0xFF));
    jpeg.append(char(0xD9));
    return jpeg;
}

QByteArray pngOfSize(int width, int height)
{
    QImage image(width, height, QImage::Format_RGB32);
    image.fill(Qt::darkGray);
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return bytes;
}

ScreenMetadata screenGrab()
{
    ScreenMetadata meta;
    meta.mime = QStringLiteral("image/png");
    meta.source = QStringLiteral("imported");
    meta.widthPx = 1170;
    meta.heightPx = 2532;
    return meta;
}

/// Answers what the test told it to. Same shape as the PR 1 fake.
class FakeScreenBackend : public IScreenBackend
{
public:
    bool isReady{false};
    ScreenReading reading;
    int calls{0};

    bool ready() const override { return isReady; }

    ScreenReading classify(const QByteArray &) override
    {
        ++calls;
        return reading;
    }
};

bool hasCategory(const ScreenVerdict &verdict, ScreenCategory category)
{
    return verdict.categories.contains(category);
}

} // namespace

class TstScreenTier0 : public QObject
{
    Q_OBJECT

private slots:
    void knownDeviceScreensMatchInBothOrientations();
    void unknownOrImpossibleDimensionsNeverMatch();
    void aCameraStampKeepsARealPhotographOut();
    void pngFromTheCameraRollFiresAtAnySize();
    void metadataComesFromTheOneExifReader();
    void closedEyesFireUnflattering();
    void openEyesAndAMissingModelBothFireNothing();
    void tier0NamesItsReasonWhileReadyStaysFalse();
    void tier0AloneNeverProposes();
    void tier0NeverUpgradesTheBackendState();
    void tier0FindingsJoinTheBackendsUnderWorstWins();
    void theOneArgScreenCarriesNoMetadata();
};

// K6, expected case. A grab has no camera behind it, so the table is asked in
// whichever orientation the file happens to be stored.
void TstScreenTier0::knownDeviceScreensMatchInBothOrientations()
{
    for (const auto &screen : kScreens) {
        const QString label =
            QStringLiteral("%1x%2").arg(screen[0]).arg(screen[1]);
        QVERIFY2(screenMatchesKnownDeviceScreen(screen[0], screen[1]), qPrintable(label));
        QVERIFY2(screenMatchesKnownDeviceScreen(screen[1], screen[0]), qPrintable(label));
    }
}

// Edge and error. A square, an off-by-one, a plain photograph shape, and the
// three impossible sizes a caller can hand in when it could not read a header.
void TstScreenTier0::unknownOrImpossibleDimensionsNeverMatch()
{
    QVERIFY(!screenMatchesKnownDeviceScreen(0, 0));
    QVERIFY(!screenMatchesKnownDeviceScreen(1170, 0));
    QVERIFY(!screenMatchesKnownDeviceScreen(0, 2532));
    QVERIFY(!screenMatchesKnownDeviceScreen(-1170, -2532));
    QVERIFY(!screenMatchesKnownDeviceScreen(1170, 2533));
    QVERIFY(!screenMatchesKnownDeviceScreen(1171, 2532));
    QVERIFY(!screenMatchesKnownDeviceScreen(2532, 2532));
    QVERIFY(!screenMatchesKnownDeviceScreen(4032, 3024));
    QVERIFY(!screenMatchesKnownDeviceScreen(800, 600));
}

// K6, the half that keeps the rule honest. A camera stamps Make and Model, and
// a phone photograph is routinely screen-shaped, so the stamp is checked first.
void TstScreenTier0::aCameraStampKeepsARealPhotographOut()
{
    ScreenMetadata meta = screenGrab();
    QVERIFY(screenIsScreenshot(meta));

    meta.make = QStringLiteral("Apple");
    QVERIFY(!screenIsScreenshot(meta));

    meta.make.clear();
    meta.model = QStringLiteral("iPhone 15 Pro");
    QVERIFY(!screenIsScreenshot(meta));

    meta.make = QStringLiteral("Apple");
    QVERIFY(!screenIsScreenshot(meta));

    // A stamp of nothing but spaces is no stamp.
    meta.make = QStringLiteral("   ");
    meta.model = QStringLiteral(" ");
    QVERIFY(screenIsScreenshot(meta));

    // A default-constructed metadata says nothing, and nothing is not a
    // screenshot: the rule has to see a positive signal before it fires.
    QVERIFY(!screenIsScreenshot(ScreenMetadata{}));
}

// K6, the second discriminator. A camera does not write PNG, so a PNG that
// arrived from the camera roll is a grab whatever its dimensions are.
void TstScreenTier0::pngFromTheCameraRollFiresAtAnySize()
{
    ScreenMetadata meta;
    meta.mime = QStringLiteral("image/png");
    meta.source = QStringLiteral("imported");
    meta.widthPx = 913;
    meta.heightPx = 477;
    QVERIFY(screenIsScreenshot(meta));

    meta.mime = QStringLiteral("IMAGE/PNG");
    QVERIFY(screenIsScreenshot(meta));

    // A JPEG at an unremarkable size is just a photograph.
    meta.mime = QStringLiteral("image/jpeg");
    QVERIFY(!screenIsScreenshot(meta));

    // A PNG this app wrote itself never came off a screen.
    meta.mime = QStringLiteral("image/png");
    meta.source = QStringLiteral("app_capture");
    QVERIFY(!screenIsScreenshot(meta));

    meta.source.clear();
    QVERIFY(!screenIsScreenshot(meta));
}

// The one EXIF reader and the one header read. A second copy of either is the
// defect the 36b0bb76 stack removed.
void TstScreenTier0::metadataComesFromTheOneExifReader()
{
    const ScreenMetadata camera =
        screenMetadataFrom(QStringLiteral("image/jpeg"), QStringLiteral("imported"),
                           jpegWithCamera(QStringLiteral("Apple"),
                                          QStringLiteral("iPhone 15 Pro")));
    QCOMPARE(camera.make, QStringLiteral("Apple"));
    QCOMPARE(camera.model, QStringLiteral("iPhone 15 Pro"));
    QCOMPARE(camera.mime, QStringLiteral("image/jpeg"));
    QCOMPARE(camera.source, QStringLiteral("imported"));
    // The stub carries no pixels, so the header read finds no size and says so
    // rather than guessing one.
    QCOMPARE(camera.widthPx, 0);
    QCOMPARE(camera.heightPx, 0);
    QVERIFY(!screenIsScreenshot(camera));

    const ScreenMetadata grab =
        screenMetadataFrom(QStringLiteral("image/png"), QStringLiteral("imported"),
                           pngOfSize(750, 1334));
    QVERIFY(grab.make.isEmpty());
    QVERIFY(grab.model.isEmpty());
    QCOMPARE(grab.widthPx, 750);
    QCOMPARE(grab.heightPx, 1334);
    QVERIFY(screenIsScreenshot(grab));

    // Error case: nothing readable at all still returns a usable struct.
    const ScreenMetadata empty =
        screenMetadataFrom(QString(), QString(), QByteArray());
    QVERIFY(empty.make.isEmpty());
    QCOMPARE(empty.widthPx, 0);
    QVERIFY(!screenIsScreenshot(empty));

    const ScreenMetadata junk =
        screenMetadataFrom(QStringLiteral("image/jpeg"), QStringLiteral("imported"),
                           QByteArray(64, 'x'));
    QCOMPARE(junk.widthPx, 0);
    QVERIFY(!screenIsScreenshot(junk));
}

// K6, the OCEC half. The eye path is the one Brief 15 PR 9 already vendored and
// already wired; ctest injects the same fakes tst_eye_state does and never
// loads ocec.onnx.
void TstScreenTier0::closedEyesFireUnflattering()
{
    FakeFaceDetector detector;
    DetectedFace face;
    face.w = 10;
    face.h = 10;
    detector.next = {face};
    FakeEyeClassifier eyes;
    eyes.closedCrops.insert(QStringLiteral("closed"));

    EyeState state;
    state.setDetector(&detector);
    state.setClassifier(&eyes);

    Tier0Screen tier0;
    tier0.setEyeState(&state);

    const QVector<ScreenFinding> fired =
        tier0.findings(QByteArrayLiteral("closed"), ScreenMetadata{});
    QCOMPARE(fired.size(), 1);
    QVERIFY(fired.first().category == ScreenCategory::Unflattering);

    // Both rules can fire on one item, and Tier 0 reports both.
    const QVector<ScreenFinding> both =
        tier0.findings(QByteArrayLiteral("closed"), screenGrab());
    QCOMPARE(both.size(), 2);
    QVERIFY(both.first().category == ScreenCategory::Screenshot);
    QVERIFY(both.last().category == ScreenCategory::Unflattering);
}

// Edge and error. Open eyes say nothing, and a Tier 0 with no eye model
// installed is silent rather than clean - it adds no finding and it also adds
// no confidence, because it never touches the reading's state.
void TstScreenTier0::openEyesAndAMissingModelBothFireNothing()
{
    FakeFaceDetector detector;
    DetectedFace face;
    face.w = 10;
    face.h = 10;
    detector.next = {face};
    FakeEyeClassifier eyes;
    eyes.closedCrops.insert(QStringLiteral("closed"));

    EyeState state;
    state.setDetector(&detector);
    state.setClassifier(&eyes);

    Tier0Screen tier0;
    tier0.setEyeState(&state);
    QVERIFY(tier0.findings(QByteArrayLiteral("open"), ScreenMetadata{}).isEmpty());
    QVERIFY(tier0.findings(QByteArray(), ScreenMetadata{}).isEmpty());

    Tier0Screen bare;
    QVERIFY(bare.findings(QByteArrayLiteral("closed"), ScreenMetadata{}).isEmpty());
    // The metadata rule still runs with no model present: it needs none.
    const QVector<ScreenFinding> grab =
        bare.findings(QByteArrayLiteral("closed"), screenGrab());
    QCOMPARE(grab.size(), 1);
    QVERIFY(grab.first().category == ScreenCategory::Screenshot);
}

// K7, the whole point of PR 3. Tier 0 names its reason - the traveler is told
// "screenshot", not merely "not screened" - and ready() stays false, because
// Tier 0 cannot see a passport or a nude.
void TstScreenTier0::tier0NamesItsReasonWhileReadyStaysFalse()
{
    NullScreenBackend backend;
    Tier0Screen tier0;
    ScreeningService service(backend);
    service.setTier0(&tier0);

    QVERIFY(!service.ready());

    const ScreenVerdict verdict = service.screen(QByteArrayLiteral("png"), screenGrab());
    QVERIFY(verdict.outcome == ScreenOutcome::HeldBack);
    QVERIFY(!verdict.classified);
    QVERIFY(verdict.reason.has_value());
    QVERIFY(*verdict.reason == ScreenCategory::Screenshot);
    QCOMPARE(verdict.categories.size(), 1);

    // Installing Tier 0 moves readiness in neither direction.
    ScreeningService bare(backend);
    QCOMPARE(bare.ready(), service.ready());
}

// K7, the dangerous half. A Tier 0 that found nothing has still not screened
// the item, so the Proposed column stays empty.
void TstScreenTier0::tier0AloneNeverProposes()
{
    NullScreenBackend backend;
    Tier0Screen tier0;
    ScreeningService service(backend);
    service.setTier0(&tier0);

    ScreenMetadata clean;
    clean.mime = QStringLiteral("image/jpeg");
    clean.source = QStringLiteral("app_capture");
    clean.widthPx = 4032;
    clean.heightPx = 3024;

    const ScreenVerdict verdict = service.screen(QByteArrayLiteral("jpeg"), clean);
    QVERIFY(verdict.outcome == ScreenOutcome::HeldBack);
    QVERIFY(!verdict.classified);
    QVERIFY(!verdict.reason.has_value());
    QVERIFY(verdict.categories.isEmpty());
    QVERIFY(!service.ready());
}

// Tier 0 contributes findings and never a state. A backend that could not
// classify still reads CannotClassify however much Tier 0 saw, so no Tier 0
// finding can ever be mistaken for a screen having happened.
void TstScreenTier0::tier0NeverUpgradesTheBackendState()
{
    FakeScreenBackend backend;
    backend.isReady = true;
    backend.reading = ScreenReading{}; // CannotClassify, no findings
    Tier0Screen tier0;
    ScreeningService service(backend);
    service.setTier0(&tier0);

    const ScreenVerdict verdict = service.screen(QByteArrayLiteral("png"), screenGrab());
    QVERIFY(!verdict.classified);
    QVERIFY(verdict.outcome == ScreenOutcome::HeldBack);
    QVERIFY(hasCategory(verdict, ScreenCategory::Screenshot));
    QCOMPARE(backend.calls, 1);
}

// K5. Tier 0's findings go through the one worst-wins path, so a document the
// model saw still outranks a screenshot the metadata saw.
void TstScreenTier0::tier0FindingsJoinTheBackendsUnderWorstWins()
{
    FakeScreenBackend backend;
    backend.isReady = true;
    backend.reading.state = ScreenReadingState::Classified;
    backend.reading.findings.append(ScreenFinding{ScreenCategory::Document, 0.9f});
    Tier0Screen tier0;
    ScreeningService service(backend);
    service.setTier0(&tier0);

    const ScreenVerdict verdict = service.screen(QByteArrayLiteral("png"), screenGrab());
    QVERIFY(verdict.classified);
    QVERIFY(verdict.outcome == ScreenOutcome::HeldBack);
    QCOMPARE(verdict.categories.size(), 2);
    QVERIFY(verdict.reason.has_value());
    QVERIFY(*verdict.reason == ScreenCategory::Document);
    QVERIFY(verdict.categories.first() == ScreenCategory::Document);
    QVERIFY(verdict.categories.last() == ScreenCategory::Screenshot);

    // A ready backend with a clean read and a Tier 0 that saw nothing is the
    // one path to Proposed, and Tier 0 being installed does not block it.
    backend.reading.findings.clear();
    ScreenMetadata plain;
    plain.mime = QStringLiteral("image/jpeg");
    plain.source = QStringLiteral("app_capture");
    QVERIFY(service.screen(QByteArrayLiteral("jpeg"), plain).outcome
            == ScreenOutcome::Proposed);
}

// The PR 1 one-argument entry point still works and hands Tier 0 no metadata,
// so the eye path runs and the screenshot rule cannot fire on a caller that
// never read a header.
void TstScreenTier0::theOneArgScreenCarriesNoMetadata()
{
    FakeFaceDetector detector;
    DetectedFace face;
    face.w = 10;
    face.h = 10;
    detector.next = {face};
    FakeEyeClassifier eyes;
    eyes.closeAny = true;

    EyeState state;
    state.setDetector(&detector);
    state.setClassifier(&eyes);

    NullScreenBackend backend;
    Tier0Screen tier0;
    tier0.setEyeState(&state);
    ScreeningService service(backend);
    service.setTier0(&tier0);

    const ScreenVerdict verdict = service.screen(QByteArrayLiteral("closed"));
    QVERIFY(verdict.reason.has_value());
    QVERIFY(*verdict.reason == ScreenCategory::Unflattering);
    QVERIFY(!hasCategory(verdict, ScreenCategory::Screenshot));
    QVERIFY(verdict.outcome == ScreenOutcome::HeldBack);
}

QTEST_MAIN(TstScreenTier0)
#include "tst_screen_tier0.moc"
