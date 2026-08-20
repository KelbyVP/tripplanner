// Direct-link dump for TripPlannerCore. No Core / Coreplugin / Network.
#include <QtTest>
#include <QFile>

class TstCoreLink : public QObject
{
    Q_OBJECT

private slots:
    void coreDoesNotLinkQtNetwork();
    void networkTargetLinksQtNetwork();
};

void TstCoreLink::coreDoesNotLinkQtNetwork()
{
    QFile f(QStringLiteral(TP_CORE_DIRECT_LINKS));
    QVERIFY2(f.open(QIODevice::ReadOnly | QIODevice::Text),
             qPrintable(f.errorString()));
    const QByteArray text = f.readAll();
    QVERIFY2(!text.contains("Qt6::Network"), text.constData());
}

void TstCoreLink::networkTargetLinksQtNetwork()
{
    QFile f(QStringLiteral(TP_NETWORK_DIRECT_LINKS));
    QVERIFY2(f.open(QIODevice::ReadOnly | QIODevice::Text),
             qPrintable(f.errorString()));
    const QByteArray text = f.readAll();
    QVERIFY2(text.contains("Qt6::Network"), text.constData());
}

QTEST_MAIN(TstCoreLink)
#include "tst_core_link.moc"
