#include "QmlNetworkKillSwitch.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QQmlEngine>
#include <QQmlNetworkAccessManagerFactory>

namespace {

class BlockedReply : public QNetworkReply
{
public:
    BlockedReply(QObject *parent, const QNetworkRequest &req,
                 QNetworkAccessManager::Operation op)
        : QNetworkReply(parent)
    {
        setRequest(req);
        setUrl(req.url());
        setOperation(op);
        setError(QNetworkReply::OperationCanceledError,
                 QStringLiteral("QML network access is blocked"));
        open(QIODevice::ReadOnly);
        QMetaObject::invokeMethod(this, [this]() {
            setFinished(true);
            emit errorOccurred(QNetworkReply::OperationCanceledError);
            emit finished();
        }, Qt::QueuedConnection);
    }

    void abort() override
    {
        if (isFinished())
            return;
        setFinished(true);
        emit finished();
    }

protected:
    qint64 readData(char *, qint64) override { return -1; }
};

class BlockedNam : public QNetworkAccessManager
{
public:
    explicit BlockedNam(QObject *parent = nullptr)
        : QNetworkAccessManager(parent)
    {
    }

protected:
    QNetworkReply *createRequest(Operation op, const QNetworkRequest &req,
                                 QIODevice *) override
    {
        return new BlockedReply(this, req, op);
    }
};

class BlockedFactory : public QQmlNetworkAccessManagerFactory
{
public:
    QNetworkAccessManager *create(QObject *parent) override
    {
        return new BlockedNam(parent);
    }
};

} // namespace

QQmlNetworkAccessManagerFactory *tpInstallQmlNetworkKillSwitch(QQmlEngine *engine)
{
    if (!engine)
        return nullptr;
    auto *factory = new BlockedFactory;
    engine->setNetworkAccessManagerFactory(factory);
    return factory;
}
