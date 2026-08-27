#include "BlockedQmlNetwork.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QQmlEngine>
#include <QQmlNetworkAccessManagerFactory>
#include <QTimer>

namespace {

class BlockedReply final : public QNetworkReply
{
public:
    explicit BlockedReply(const QNetworkRequest &req, QObject *parent)
        : QNetworkReply(parent)
    {
        setRequest(req);
        setUrl(req.url());
        setError(QNetworkReply::OperationCanceledError, QStringLiteral("blocked"));
        setErrorString(QStringLiteral("blocked"));
        setFinished(true);
        open(QIODevice::ReadOnly);
        QTimer::singleShot(0, this, [this]() {
            emit errorOccurred(QNetworkReply::OperationCanceledError);
            emit finished();
        });
    }

    void abort() override {}

protected:
    qint64 readData(char *, qint64) override { return -1; }
};

class BlockedNam final : public QNetworkAccessManager
{
public:
    using QNetworkAccessManager::QNetworkAccessManager;

protected:
    QNetworkReply *createRequest(Operation op, const QNetworkRequest &req,
                                 QIODevice *outgoing) override
    {
        const QString scheme = req.url().scheme();
        if (scheme == QLatin1String("qrc") || scheme == QLatin1String("file")
            || scheme.isEmpty()) {
            return QNetworkAccessManager::createRequest(op, req, outgoing);
        }
        return new BlockedReply(req, this);
    }
};

class BlockedFactory final : public QQmlNetworkAccessManagerFactory
{
public:
    QNetworkAccessManager *create(QObject *parent) override
    {
        return new BlockedNam(parent);
    }
};

} // namespace

void installBlockedQmlNetwork(QQmlEngine *engine)
{
    if (!engine)
        return;
    engine->setNetworkAccessManagerFactory(new BlockedFactory);
}
