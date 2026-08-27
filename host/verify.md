## Sub-features

Artwork, caption, day-identity, occasion, walk, and check-in channels on one `AssetChannel`. `DayTripRepository` compiles here (it includes `AssetChannel`). PocketBase hooks and migrations under `pb_hooks` / `pb_migrations`. Host CLI under `host/tools/`. Production copy destination stays `Z:\Dad\Coding\TripPlanner\pb\`.

## How to get to it (user POV)

Not a screen. `app/main.cpp` registers `setCreateAttach`; `app/SessionAttach.cpp` runs the two `ArtworkSession::attachTo` overloads so Today and Leave-by share one session. Pipeline workers on Dad2023 write the bundles the client ships.

Good: Today and Leave-by read last-good then live rows; walk, artwork, and caption manifests are pipeline exports.

## Gotchas

Only `TripPlannerNetwork` links `Qt6::Network`; `TripPlannerHost` uses `tp_forbid_network`. `ArtworkSession.cpp` must not include ViewModel headers; attach lives in `app/SessionAttach.cpp`. verify-ui fails a literal `:8091`, `100.102.12.105`, or `PocketBase` in the Qt channel. I3: new subjects are catalog rows, new asset types are descriptors.
