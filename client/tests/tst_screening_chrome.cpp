// Brief 19 PR 5. The copy on the proposed-share gallery, and the structural
// guard the brief's risk table asks for: no bulk override.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QMetaMethod>
#include <QRegularExpression>
#include <QSet>

#include "screening/ScreeningViewModel.h"

class TstScreeningChrome : public QObject
{
    Q_OBJECT

private slots:
    void groupTitlesAreTheOnesTheSpecNames();
    void noStringCarriesAPercentage();
    void noStringRunsLongerThanTheLiteralCap();
    void noBulkOverrideIsReachable();
    void everyOverridePathNamesExactlyOneItem();
};

namespace {

int words(const QString &text)
{
    if (text.trimmed().isEmpty())
        return 0;
    return text.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts).size();
}

QStringList allStrings(const ScreeningViewModel &vm)
{
    QStringList out{vm.pageTitle(),      vm.proposedTitle(),     vm.heldBackTitle(),
                    vm.proposedEmptyLine(), vm.heldBackEmptyLine(), vm.overrideLabel(),
                    vm.undoLabel(),      vm.overriddenLabel(),   vm.unreadableLine(),
                    vm.backLabel()};
    // notReadyLine is empty while a ready backend is installed, and this
    // ViewModel has none, so it is the shipping line here.
    out.append(vm.notReadyLine());
    for (int i = 0; i < kScreenCategoryCount; ++i)
        out.append(vm.reasonLineFor(static_cast<ScreenCategory>(i)));
    return out;
}

} // namespace

void TstScreeningChrome::groupTitlesAreTheOnesTheSpecNames()
{
    // product-spec 10.7 names the two groups. The screen uses those words.
    ScreeningViewModel vm(nullptr);
    QCOMPARE(vm.proposedTitle(), QStringLiteral("Proposed"));
    QCOMPARE(vm.heldBackTitle(), QStringLiteral("Held back"));
}

void TstScreeningChrome::noStringCarriesAPercentage()
{
    // Brief 18 K29, carried forward: no percentage on screen. A confidence
    // number invites the traveler to argue with the classifier.
    ScreeningViewModel vm(nullptr);
    for (const QString &line : allStrings(vm))
        QVERIFY2(!line.contains(QLatin1Char('%')), qPrintable(line));
}

void TstScreeningChrome::noStringRunsLongerThanTheLiteralCap()
{
    // word_budget_check.py caps a standing literal at 12 words. These are
    // binds rather than literals, so the gate does not count them; the cap
    // still applies, because the screen is the same screen.
    ScreeningViewModel vm(nullptr);
    for (const QString &line : allStrings(vm)) {
        QVERIFY2(!line.trimmed().isEmpty(), "every gallery string ships text");
        QVERIFY2(words(line) <= 12, qPrintable(line));
    }
}

void TstScreeningChrome::noBulkOverrideIsReachable()
{
    // Brief 19 risk table: "An override becomes a habit - No bulk override."
    // A guard in prose is the failure mode this repository keeps re-learning,
    // so the shape is asserted off the metaobject instead.
    const QMetaObject &mo = ScreeningViewModel::staticMetaObject;
    QSet<QString> overrideMethods;
    for (int i = mo.methodOffset(); i < mo.methodCount(); ++i) {
        const QMetaMethod method = mo.method(i);
        const QString name = QString::fromLatin1(method.name());
        if (name.contains(QStringLiteral("verride"), Qt::CaseInsensitive))
            overrideMethods.insert(name);
        // No invokable takes a list of items. A list is the bulk shape.
        for (int p = 0; p < method.parameterCount(); ++p) {
            const QByteArray type = method.parameterTypeName(p);
            QVERIFY2(!type.contains("List") && !type.contains("Vector"),
                     qPrintable(name + QLatin1Char(' ') + QString::fromLatin1(type)));
        }
    }
    QSet<QString> expected{QStringLiteral("overrideHeldBack"), QStringLiteral("undoOverride")};
    QCOMPARE(overrideMethods, expected);
}

void TstScreeningChrome::everyOverridePathNamesExactlyOneItem()
{
    const QMetaObject &mo = ScreeningViewModel::staticMetaObject;
    int checked = 0;
    for (int i = mo.methodOffset(); i < mo.methodCount(); ++i) {
        const QMetaMethod method = mo.method(i);
        const QString name = QString::fromLatin1(method.name());
        if (!name.contains(QStringLiteral("verride"), Qt::CaseInsensitive))
            continue;
        QCOMPARE(method.parameterCount(), 1);
        QCOMPARE(method.parameterTypeName(0), QByteArray("QString"));
        ++checked;
    }
    QCOMPARE(checked, 2);
}

QTEST_MAIN(TstScreeningChrome)
#include "tst_screening_chrome.moc"
