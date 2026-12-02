#pragma once

// Pin placement for the flight route map. The map used to compute this in
// QML; the sheet and the card both paint the same rule.
namespace TravelRoutePins {

double pinX(int index, int stopCount, double width);

}
