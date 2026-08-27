## Sub-features

Artwork, caption, day-identity, occasion, walk, and check-in channels on one `AssetChannel`. `DayTripRepository` compiles here (it includes `AssetChannel`). PocketBase hooks and migrations under `pb_hooks` / `pb_migrations`. Host CLI under `host/tools/`. Production copy destination stays `Z:\Dad\Coding\TripPlanner\pb\`.

## How to get to it (user POV)

Not a screen. Today and Leave-by read last-good and live rows this home serves. Pipeline workers on Dad2023 write the bundles the client ships.

## Gotchas

Only `TripPlannerNetwork` links `Qt6::Network`. `ArtworkSession.cpp` must not include ViewModel headers; attach lives in `app/SessionAttach.cpp`. No `:8091`, `100.102.12.105`, or `PocketBase` literal in the Qt channel. I3: new subjects are catalog rows, new asset types are descriptors.
