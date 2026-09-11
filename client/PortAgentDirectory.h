#pragma once

#include <QString>

struct PortAgentContact {
    QString agencyName;
    QString phone;
    QString emergencyPhone;
    QString address;
    QString localEmergencyNumber;
};

class PortAgentDirectory {
public:
    static PortAgentContact contactForPort(const QString &portName);
};
