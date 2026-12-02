#pragma once

#include <QString>

/// The one reader of the process environment for the trip app.
/// Call sites take a field. They do not call qEnvironmentVariable themselves.
struct AppConfig {
    QString url;
    QString artworkEmail;
    QString artworkPassword;
    QString packingEmail;
    QString packingPassword;
    QString memoriesEmail;
    QString memoriesPassword;
    QString tripId;
    QString reservation;
    QString liveDate;
    QString travelSyncUrl;
    QString scopeId;
    QString driveClientId;
    QString inviteCode;
    QString deviceLabel;
    QString fleetDoorUrl;

    static AppConfig fromEnvironment()
    {
        AppConfig config;
        config.url = qEnvironmentVariable("TP_URL").trimmed();
        config.artworkEmail = qEnvironmentVariable("TP_ARTWORK_EMAIL").trimmed();
        config.artworkPassword = qEnvironmentVariable("TP_ARTWORK_PASSWORD");
        config.packingEmail = qEnvironmentVariable("TP_PACKING_EMAIL").trimmed();
        config.packingPassword = qEnvironmentVariable("TP_PACKING_PASSWORD");
        config.memoriesEmail = qEnvironmentVariable("TP_MEMORIES_EMAIL").trimmed();
        config.memoriesPassword = qEnvironmentVariable("TP_MEMORIES_PASSWORD");
        config.tripId = qEnvironmentVariable("TP_TRIP_ID").trimmed();
        config.reservation = qEnvironmentVariable("TP_TRIP_RESERVATION").trimmed();
        config.liveDate = qEnvironmentVariable("TP_LIVE_DATE").trimmed();
        config.travelSyncUrl = qEnvironmentVariable("TP_TRAVEL_SYNC_URL").trimmed();
        config.scopeId = qEnvironmentVariable("TP_SCOPE_ID").trimmed();
        config.driveClientId = qEnvironmentVariable("TP_GOOGLE_DRIVE_CLIENT_ID");
        config.inviteCode = qEnvironmentVariable("TP_INVITE_CODE").trimmed();
        config.deviceLabel = qEnvironmentVariable("TP_DEVICE_LABEL");
        config.fleetDoorUrl = qEnvironmentVariable("TP_FLEET_DOOR_URL").trimmed();
        return config;
    }

    bool hasUrl() const { return !url.isEmpty(); }
};
