## Sub-features

Device registration and the first-run overlay. The view model is compiled into TripPlannerHost.

## How to get to it (user POV)

A new install opens the onboarding overlay before Today. Look-lock does not stop on it.

## Gotchas

The view model stays on TripPlannerHost. TripPlannerHost must not link Qt Network. The overlay QML is a client resource, not a second module.
