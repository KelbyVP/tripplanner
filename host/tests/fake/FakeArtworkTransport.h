#pragma once

#include "IAssetTransport.h"

#include <QHash>
#include <QPair>
#include <QTimer>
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
class FakeArtworkTransport : public IAssetTransport
{
public:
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

    void setAutoDeliver(bool on) { m_autoDeliver = on; }
    void setEmptyIds(bool on) { m_emptyIds = on; }

    void deliver(const QString &requestId)
    {
        for (int i = 0; i < m_held.size(); ++i) {
            if (m_held.at(i).first == requestId) {
                const auto held = m_held.takeAt(i);
                emit m_transportSignals.finished(held.first, held.second);
                return;
            }
        }
    }

    void deliverAll()
    {
        const auto held = m_held;
        m_held.clear();
        for (const auto &item : held)
            emit m_transportSignals.finished(item.first, item.second);
    }

    QString get(const QUrl &url, const QString &bearer) override
    {
        return start(QStringLiteral("GET"), url, bearer, QByteArray());
    }

    QString post(const QUrl &url, const QString &bearer, const QByteArray &json) override
    {
        return start(QStringLiteral("POST"), url, bearer, json);
    }

    QString patch(const QUrl &url, const QString &bearer, const QByteArray &json) override
    {
        return start(QStringLiteral("PATCH"), url, bearer, json);
    }

    QString destroy(const QUrl &url, const QString &bearer) override
    {
        return start(QStringLiteral("DELETE"), url, bearer, QByteArray());
    }

    AssetTransportSignals *transportSignals() const override
    {
        return &m_transportSignals;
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

    QString start(const QString &method, const QUrl &url, const QString &bearer,
                  const QByteArray &json)
    {
        ArtworkCall call;
        call.method = method;
        call.url = url;
        call.bearer = bearer;
        call.json = json;
        m_calls.append(call);
        if (m_emptyIds)
            return {};
        const QString id = QStringLiteral("r%1").arg(++m_nextId);
        const ArtworkReply reply = lookup(method, url);
        if (m_autoDeliver) {
            QTimer::singleShot(0, &m_transportSignals, [this, id, reply] {
                emit m_transportSignals.finished(id, reply);
            });
        } else {
            m_held.append(qMakePair(id, reply));
        }
        return id;
    }

    mutable AssetTransportSignals m_transportSignals;
    QHash<QString, ArtworkReply> m_scripts;
    QHash<QString, QVector<ArtworkReply>> m_once;
    QVector<ArtworkCall> m_calls;
    QVector<QPair<QString, ArtworkReply>> m_held;
    int m_nextId{0};
    bool m_autoDeliver{true};
    bool m_emptyIds{false};
};

using FakeAssetTransport = FakeArtworkTransport;
