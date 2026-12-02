#include "PortAgentDirectory.h"

#include "PortPack.h"

PortAgentContact PortAgentDirectory::contactForPort(const QString &portName)
{
    return PortPack::contactFor(portName);
}
