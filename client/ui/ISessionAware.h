#pragma once

class ServerSession;

/// A screen that reads the trip session. Screening is not one of these:
/// it reads the device capture index and nothing the session owns.
class ISessionAware
{
public:
    virtual ~ISessionAware() = default;
    virtual void attachSession(ServerSession *session) = 0;
};
