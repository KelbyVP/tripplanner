#include "QmlNetworkKillSwitch.h"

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
    explicit BlockedReply(QObject *parent, QNetworkAccessManager::Operation op,
                          const QNetworkRequest &req)
        : QNetworkReply(parent)
    {
        setRequest(req);
        setOperation(op);
        setError(OperationCanceledError, QString());
        open(ReadOnly);
        setFinished(true);
        QTimer::singleShot(0, this, [this] {
            char unused;
            (void)readData(&unused, 1);
            emit finished();
        });
    }

    ~BlockedReply() override { abort(); }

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
                                 QIODevice *) override
    {
        return new BlockedReply(this, op, req);
    }
};

class BlockedNamFactory final : public QQmlNetworkAccessManagerFactory
{
public:
    QNetworkAccessManager *create(QObject *parent) override
    {
        return new BlockedNam(parent);
    }
};

} // namespace

void installQmlNetworkKillSwitch(QQmlEngine &engine)
{
    static BlockedNamFactory factory;
    engine.setNetworkAccessManagerFactory(&factory);
}
