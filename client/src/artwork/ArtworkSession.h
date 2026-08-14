#pragma once

#include <QObject>

class ArtworkChannel;
class CaptionChannel;

/// Owns the production transport and channel. Header stays off Qt Network.
class ArtworkSession : public QObject
{
    Q_OBJECT

public:
    explicit ArtworkSession(QObject *parent = nullptr);
    ~ArtworkSession() override;

    void configureFromEnvironment();
    ArtworkChannel *channel();
    CaptionChannel *captionChannel();

private:
    class Impl;
    Impl *m_impl;
};
