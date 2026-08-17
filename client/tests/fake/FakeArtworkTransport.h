#pragma once

#include "ArtworkTransport.h"

#include <QHash>
#include <QMetaObject>
#include <QUrl>
#include <QVector>

/// One recorded GET or POST. Tests assert method, path, bearer, and body.
struct ArtworkCall {
    QString method;
    QUrl url;
    QString bearer;
    QByteArray json;
};

/// Scripted GET/POST by method plus path. Never opens a socket.
class FakeAssetTransport : public IAssetTransport
{
public:
    AssetTransportSignals &notifier() override { return m_signals; }

    void script(const QString &method, const QString &path, const ArtworkReply &reply)
    {
        m_scripts.insert(key(method, path), reply);
    }

    /// One-shot reply consumed before the standing script for that key.
    void scriptOnce(const QString &method, const QString &path, const ArtworkReply &reply)
    {
        m_once[key(method, path)].append(reply);
    }

    const QVector<ArtworkCall> &calls() const { return m_calls; }

    int count(const QString &method, const QString &path) const
    {
        int n = 0;
        for (const ArtworkCall &call : m_calls) {
            if (call.method == method && call.url.path() == path)
                ++n;
        }
        return n;
    }

    ArtworkReply get(const QUrl &url, const QString &bearer) override
    {
        ArtworkCall call;
        call.method = QStringLiteral("GET");
        call.url = url;
        call.bearer = bearer;
        m_calls.append(call);
        return lookup(call.method, url);
    }

    ArtworkReply post(const QUrl &url, const QString &bearer,
                      const QByteArray &json) override
    {
        ArtworkCall call;
        call.method = QStringLiteral("POST");
        call.url = url;
        call.bearer = bearer;
        call.json = json;
        m_calls.append(call);
        return lookup(call.method, url);
    }

    void getAsync(const QUrl &url, const QString &bearer) override
    {
        queueFinished(get(url, bearer));
    }

    void postAsync(const QUrl &url, const QString &bearer,
                   const QByteArray &json) override
    {
        queueFinished(post(url, bearer, json));
    }

private:
    static QString key(const QString &method, const QString &path)
    {
        return method + QLatin1Char(' ') + path;
    }

    ArtworkReply lookup(const QString &method, const QUrl &url)
    {
        const QString k = key(method, url.path());
        auto once = m_once.find(k);
        if (once != m_once.end() && !once.value().isEmpty()) {
            const ArtworkReply reply = once.value().takeFirst();
            if (once.value().isEmpty())
                m_once.erase(once);
            return reply;
        }
        if (!m_scripts.contains(k)) {
            ArtworkReply miss;
            miss.status = 0;
            miss.error = QStringLiteral("no scripted reply");
            return miss;
        }
        return m_scripts.value(k);
    }

    void queueFinished(const ArtworkReply &reply)
    {
        // Queue so getAsync/postAsync return before the reply arrives.
        QMetaObject::invokeMethod(&m_signals, [this, reply]() {
            emit m_signals.finished(reply);
        }, Qt::QueuedConnection);
    }

    AssetTransportSignals m_signals;
    QHash<QString, ArtworkReply> m_scripts;
    QHash<QString, QVector<ArtworkReply>> m_once;
    QVector<ArtworkCall> m_calls;
};

using FakeArtworkTransport = FakeAssetTransport;
