// QML NAM kill switch: a remote Image reaches Error without opening a socket.
#include "TpNoModalDialogs.h"

#include <QGuiApplication>
#include <QtTest>

#include "QmlNetworkKillSwitch.h"

#include <QCoreApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QScopedPointer>
#include <QThread>

class TstNetworkKillSwitch : public QObject
{
    Q_OBJECT

private slots:
    void remoteQmlImageReachesErrorBehindKillSwitch();
};

void TstNetworkKillSwitch::remoteQmlImageReachesErrorBehindKillSwitch()
{
    QQmlEngine engine;
    installQmlNetworkKillSwitch(engine);
    QQmlComponent component(&engine);
    component.setData(
        QByteArrayLiteral(
            "import QtQuick\n"
            "Image { objectName: \"remote\"; "
            "source: \"http://192.0.2.1/blocked.png\" }\n"),
        QUrl());
    QScopedPointer<QObject> root(component.create());
    QVERIFY2(root, qPrintable(component.errorString()));
    // QQuickPixmapReader fetches http Image on a LowestPriority thread.
    QThread::msleep(150);
    QCoreApplication::processEvents();
    QCOMPARE(root->property("status").toInt(), 3);
    root.reset();
}

QTEST_MAIN(TstNetworkKillSwitch)
#include "tst_network_kill_switch.moc"
