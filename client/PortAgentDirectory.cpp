#include "PortAgentDirectory.h"

PortAgentContact PortAgentDirectory::contactForPort(const QString &portName)
{
    if (portName == "Halifax") {
        return {"F.K. Warren Ltd.", "+1 902 423 8136", "+1 902 423 8136", "2000 Barrington St, Halifax", "911"};
    } else if (portName == "Sydney NS") {
        return {"F.K. Warren Ltd.", "+1 902 562 3131", "+1 902 562 3131", "1250 Vulcan Ave, Sydney", "911"};
    } else if (portName == "Ponta Delgada") {
        return {"Bensaude Shipping", "+351 296 205 100", "+351 296 205 100", "Largo Vasco Bensaude 13, Ponta Delgada", "112"};
    } else if (portName == "Madeira") {
        return {"Blandy Shipping", "+351 291 200 620", "+351 291 200 620", "Avenida do Mar, Funchal", "112"};
    } else if (portName == "Gibraltar") {
        return {"MH Bland", "+350 200 75060", "+350 200 75060", "Cloister Building, Irish Town", "999"};
    } else if (portName == "Motril") {
        return {"Motril Port Agency", "+34 958 60 12 11", "+34 958 60 12 11", "Puerto Comercial, Motril", "112"};
    } else if (portName == "Melilla") {
        return {"Melilla Port Agency", "+34 952 69 00 00", "+34 952 69 00 00", "Estacion Maritima, Melilla", "112"};
    } else if (portName == "Ibiza") {
        return {"Ibiza Port Agency", "+34 971 31 11 11", "+34 971 31 11 11", "Puerto de Ibiza, Ibiza", "112"};
    } else if (portName == "Palma de Mallorca") {
        return {"Palma Port Agency", "+34 971 72 22 22", "+34 971 72 22 22", "Muelle de Poniente, Palma", "112"};
    } else if (portName == "Barcelona") {
        return {"BCN Port Agency", "+34 93 442 33 44", "+34 93 442 33 44", "Moll Adossat, Barcelona", "112"};
    }

    return {"Ship Guest Services", "Dial 0", "Dial 0", "Deck 5 Midship", ""};
}
