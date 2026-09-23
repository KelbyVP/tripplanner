// TDD 01 6.4.4, step 3.7, gaps S20 / S21 / S31, defect D-9. The QML singleton
// `Viewport`. One input - the viewport - one structural answer out of the
// breakpoint table, and the text scale Theme.sp() reads. The table's other
// columns are asserted in kit/tests/tst_layout_catalogue.cpp, where they are
// data rather than an unused export.
#include "TpNoModalDialogs.h"

#include <QtTest>

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QMap>
#include <QRegularExpression>

#include <limits>

#include "LayoutService.h"

namespace {

/// Every directory whose QML the shipped app actually loads. Test QML is
/// deliberately absent: a member only a test reads is the whole defect.
/// A member named only in a comment has no caller. `append-only.mjs` strips
/// comments for the same reason, and this sweep would otherwise read
/// Theme.qml's own explanation of why it does not call `Viewport.sp()` as a
/// call to it.
QString withoutComments(const QString &text)
{
    static const QRegularExpression comments(
        QStringLiteral("//[^\\n]*|/\\*.*?\\*/"),
        QRegularExpression::DotMatchesEverythingOption);
    QString stripped = text;
    return stripped.remove(comments);
}

QString shippedQmlText()
{
    const QStringList roots{
        QStringLiteral("app/qml"),
        QStringLiteral("client/qml"),
        QStringLiteral("features/today/qml"),
        QStringLiteral("features/leave-by/qml"),
    };
    QString all;
    for (const QString &root : roots) {
        const QString dir = QDir(QStringLiteral(TP_REPO_ROOT)).filePath(root);
        QDirIterator it(dir, QStringList{QStringLiteral("*.qml")}, QDir::Files,
                        QDirIterator::Subdirectories);
        while (it.hasNext()) {
            QFile file(it.next());
            if (file.open(QIODevice::ReadOnly))
                all += withoutComments(QString::fromUtf8(file.readAll()))
                       + QLatin1Char('\n');
        }
    }
    return all;
}

/// The names `Viewport` puts on the QML surface: every Q_PROPERTY and every
/// Q_INVOKABLE, read out of the header rather than listed here, so a member
/// added tomorrow is swept without anyone remembering to add it.
QStringList exportedMembers()
{
    QFile header(QDir(QStringLiteral(TP_REPO_ROOT))
                     .filePath(QStringLiteral("client/LayoutService.h")));
    if (!header.open(QIODevice::ReadOnly))
        return {};
    const QString text = QString::fromUtf8(header.readAll());

    QStringList names;
    static const QRegularExpression property(
        QStringLiteral("Q_PROPERTY\\(\\s*[\\w:<>\\*&]+\\s+(\\w+)\\s"));
    static const QRegularExpression invokable(
        QStringLiteral("Q_INVOKABLE\\s+[^(\\n]*?(\\w+)\\s*\\("));
    for (const QRegularExpression &pattern : {property, invokable}) {
        QRegularExpressionMatchIterator it = pattern.globalMatch(text);
        while (it.hasNext()) {
            const QString name = it.next().captured(1);
            if (!names.contains(name))
                names.append(name);
        }
    }
    return names;
}

/// A member with no shipped caller may stay only with a reason on the record.
/// The map is checked in both directions, so a stale entry fails too.
const QMap<QString, QString> &allowedWithoutAShippedCaller()
{
    static const QMap<QString, QString> allowed{
        {QStringLiteral("sizeClass"),
         QStringLiteral(
             "app-spec 3.1's three classes are asserted through this one "
             "answer by app/tests/qml-matrix/tst_width_matrix.qml, and "
             "client/tools/width_class_check.ps1 cross-checks that matrix "
             "against kit/LayoutCatalogue.cpp as a named gate step. `compact` "
             "is derived from it and cannot tell medium from expanded.")},
    };
    return allowed;
}

} // namespace

class TstLayoutService : public QObject
{
    Q_OBJECT

private slots:
    void aFreshServiceIsCompact();
    void theViewportDrivesTheSizeClass();
    void theSameViewportTwiceEmitsOnce();
    void compactAgreesWithTheSizeClass();
    void densityRefusesZeroOrLess();
    void textScaleIsClampedByTheCatalogue();
    void theSameTextScaleTwiceEmitsOnce();
    void everyExportedMemberHasAShippedCaller();
};

void TstLayoutService::aFreshServiceIsCompact()
{
    // Before the shell has a size, the narrowest layout is the safe answer.
    LayoutService layout(nullptr);
    QCOMPARE(layout.sizeClass(), QStringLiteral("compact"));
    QCOMPARE(layout.textScale(), 1.0);
    QCOMPARE(layout.density(), 1.0);
}

void TstLayoutService::theViewportDrivesTheSizeClass()
{
    // The width decides the class and the class is the whole structural
    // answer. What each class implies - pane count, nav style, sheet style,
    // margin - is the table's, and kit/tests/tst_layout_catalogue.cpp asserts
    // every column of it.
    LayoutService layout(nullptr);
    layout.setViewport(400, 900);
    QCOMPARE(layout.sizeClass(), QStringLiteral("compact"));
    layout.setViewport(800, 600);
    QCOMPARE(layout.sizeClass(), QStringLiteral("medium"));
    layout.setViewport(1600, 1000);
    QCOMPARE(layout.sizeClass(), QStringLiteral("expanded"));
}

void TstLayoutService::theSameViewportTwiceEmitsOnce()
{
    // A window emits width and height changes separately, so the shell calls
    // this on every frame of a drag. A repaint per identical call would rebind
    // every screen.
    LayoutService layout(nullptr);
    QSignalSpy spy(&layout, &LayoutService::viewportChanged);
    layout.setViewport(400, 900);
    QCOMPARE(spy.count(), 1);
    layout.setViewport(400, 900);
    QCOMPARE(spy.count(), 1);
    layout.setViewport(401, 900);
    QCOMPARE(spy.count(), 2);
}

void TstLayoutService::compactAgreesWithTheSizeClass()
{
    // `compact` is the one class the shell draws differently - full bleed
    // against the device card - so it is the one class with a boolean.
    LayoutService layout(nullptr);
    layout.setViewport(400, 900);
    QVERIFY(layout.compact());
    layout.setViewport(800, 900);
    QVERIFY(!layout.compact());
    layout.setViewport(1600, 900);
    QVERIFY(!layout.compact());
}

void TstLayoutService::densityRefusesZeroOrLess()
{
    // A zero density collapses every measurement on the screen to nothing, so
    // an unusable value keeps the last good one rather than being applied.
    LayoutService layout(nullptr);
    layout.setDensity(2.0);
    layout.setDensity(2.0);
    layout.setDensity(0.0);
    QCOMPARE(layout.density(), 2.0);
    layout.setDensity(-1.0);
    QCOMPARE(layout.density(), 2.0);
    // A comparison against NaN is false in both directions, so `density <= 0`
    // waves it through and every size Theme.sp() answers is NaN from then on.
    // clampTextScale and forWidth both name NaN; this guard did not.
    layout.setDensity(std::numeric_limits<qreal>::quiet_NaN());
    QCOMPARE(layout.density(), 2.0);
}

void TstLayoutService::textScaleIsClampedByTheCatalogue()
{
    LayoutService layout(nullptr);
    layout.setTextScale(3.0);
    QCOMPARE(layout.textScale(), 2.0);
    layout.setTextScale(0.25);
    QCOMPARE(layout.textScale(), 1.0);
}

void TstLayoutService::theSameTextScaleTwiceEmitsOnce()
{
    LayoutService layout(nullptr);
    QSignalSpy spy(&layout, &LayoutService::textScaleChanged);
    layout.setTextScale(1.5);
    QCOMPARE(spy.count(), 1);
    layout.setTextScale(1.5);
    QCOMPARE(spy.count(), 1);
    // Clamped values collapse too: 3.0 and 4.0 are both 2.0.
    layout.setTextScale(3.0);
    QCOMPARE(spy.count(), 2);
    layout.setTextScale(4.0);
    QCOMPARE(spy.count(), 2);
}

void TstLayoutService::everyExportedMemberHasAShippedCaller()
{
    // Defect D-9. A table step is not a licence for dead API: `Viewport` put
    // the whole breakpoint row on the QML surface and the shipped shell read
    // three of the fourteen members. The same shape `ActionCatalogue::ids()`
    // was deleted for. This sweep is the guard, so the surface cannot grow a
    // caller-less member again.
    const QStringList members = exportedMembers();
    QVERIFY2(members.size() >= 3, "the header parse found nothing to sweep");

    const QString qml = shippedQmlText();
    QVERIFY2(qml.contains(QStringLiteral("Viewport.")),
             "the shipped QML sweep read no Viewport call at all");

    QStringList orphans;
    for (const QString &name : members) {
        if (allowedWithoutAShippedCaller().contains(name)) {
            QVERIFY2(!allowedWithoutAShippedCaller().value(name).isEmpty(),
                     qPrintable(name + QStringLiteral(" is allowed with no reason")));
            continue;
        }
        const QRegularExpression call(
            QStringLiteral("\\bViewport\\.") + QRegularExpression::escape(name)
            + QStringLiteral("\\b"));
        if (!qml.contains(call))
            orphans.append(name);
    }
    QVERIFY2(orphans.isEmpty(),
             qPrintable(QStringLiteral("Viewport members no shipped QML calls: ")
                        + orphans.join(QStringLiteral(", "))));

    // The other direction: an allowlist entry naming a member that no longer
    // exists is a citation for nothing, and would hide the next orphan.
    for (const QString &name : allowedWithoutAShippedCaller().keys()) {
        QVERIFY2(members.contains(name),
                 qPrintable(QStringLiteral("allowlisted member is gone: ") + name));
    }
}

QTEST_MAIN(TstLayoutService)
#include "tst_layout_service.moc"
