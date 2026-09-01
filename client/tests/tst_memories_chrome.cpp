#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QRegularExpression>

#include "fake/FakeCaptureIndex.h"
#include "memories/MemoriesViewModel.h"

class TstMemoriesChrome : public QObject
{
    Q_OBJECT

private slots:
    void emptyLineIsTwoWords();
    void noPercentageStrings();
};

namespace {

int words(const QString &text)
{
    if (text.trimmed().isEmpty())
        return 0;
    return text.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts).size();
}

} // namespace

void TstMemoriesChrome::emptyLineIsTwoWords()
{
    MemoriesViewModel vm(nullptr);
    QCOMPARE(words(vm.emptyLine()), 2);
    QCOMPARE(words(vm.keepLabel()) + words(vm.trashAction()) + words(vm.confirmLabel()), 3);
}

void TstMemoriesChrome::noPercentageStrings()
{
    MemoriesViewModel vm(nullptr);
    QVERIFY(!vm.emptyLine().contains(QLatin1Char('%')));
    QVERIFY(!vm.bannerLine().contains(QLatin1Char('%')));
    QVERIFY(!vm.shareDayLabel().contains(QLatin1Char('%')));
    QVERIFY(!vm.confidenceWord().contains(QLatin1Char('%')));
    QVERIFY(!vm.shareDayBlockedLine().contains(QLatin1Char('%')));
}

QTEST_MAIN(TstMemoriesChrome)
#include "tst_memories_chrome.moc"
