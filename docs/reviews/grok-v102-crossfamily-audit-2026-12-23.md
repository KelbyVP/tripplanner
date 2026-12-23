# Cross-family audit of TripPlanner 1.0.2

Date: 23 December 2026, 3:27 PM Pacific Time.
Branch: `ship/complete-v1-grok-hardening`, stacked on `ship/complete-v1`.
This pass did not merge to `master`, did not publish a release, and did not connect to the production server.

## What changed

A deleted phone can no longer keep reading. List, view, file download, file-token, session refresh, and realtime subscribe now run the same device check the write routes already ran. A password user who never redeemed an invite is unchanged. If the invite lookup itself throws for a reason other than "no row", the request is refused.

A booking that was edited on this phone is no longer replaced by a newer remote copy. The local row stays, the conflict sheet records both copies, and the phone does not push that row while it is contested. The same hold applies to a trip, segment, occasion, or expense that was just pushed and has not yet come back as an echo, when the remote body is newer and different.

Approve on the screening screen writes the share onto this phone's capture ledger. The item's scope becomes the open trip. Closing the screen no longer forgets that choice. Revoke puts the item back in the personal scope.

Choosing a trip whose fixture key is `roadtrip_west` loads that fixture. It no longer keeps the Escape calendar that was already on screen. A last-good day list from another trip is not painted when the open trip id is different.

An update file that is shorter than the size in the manifest is deleted, even when the SHA-256 of those short bytes matches the pin. A download that ends before the advertised Content-Length is also refused.

Diary rows and the port emergency title row grow with the type size, so a 200% text scale does not clip the note or the Close label inside a fixed 72 px or 24 px box.

## What this pass did not change

These are real gaps against `D:\Projects\TripPlanner\docs\app-spec.md`. They are not fixed here.

The fifth skin in `D:\Projects\TripPlanner\kit\SkinCatalogue.cpp` is Chartroom, and `D:\Projects\TripPlanner\kit\tests\tst_skin_catalogue.cpp` locks that list. Deck and Night ashore page fills are the light kraft colors, not `#0B1B2E` and `#05070B`. Plain is not a skin. Changing that is a visual product change across every screen, and this pass did not rewrite the catalogue.

A window wider than 1040 dp is still one column and a bottom bar. `D:\Projects\TripPlanner\app\qml\AppFrame.qml` does not mount the three panes in `D:\Projects\TripPlanner\kit\LayoutCatalogue.cpp`.

Ctrl+K, Ctrl+N, and Ctrl+S stay disabled. There is no handler behind them. Esc is wired.

Screening and face models still run `Run()` on the thread that called them. Video decode uses a worker, then the caller waits. Scene-change times from `QtScreenMedia` are empty, so a clip is sampled on a fixed cadence only. A model file that fails its SHA-256 check stays failed until the process restarts.

Approve records the share on the device ledger. It does not write a `published_media` row. That copy is the follow-on named in the memories design notes, and there is still no client writer for it.

The Drive upload body omits `parents` when the folder id is empty. The Memories backup controller already refuses an empty folder id before that call. `putFileLater` does not. `index.json` is not uploaded by the base manifest method. The Drive refresh token in `captures/secrets.json` is not wrapped the way the Windows login token is. On Android the login token is still plain application settings. If Windows `CryptProtectData` fails, the login token is stored in the clear.

A user created by an invite is a scope member before the invite is redeemed. Until redeem, the device check treats that user like a legacy password user, so there is no device to revoke. A device owner can also clear `revoked_on` on another of their devices with a patch. Delete of the device row still sticks.

A server delete that arrives while a catalog row is waiting for its own echo is not applied, so the row can remain on the phone. A new booking with no day-cache scope still falls back to the personal home scope.

## How this was checked

Each fix above had a failing test first, then a passing run of that test. The three full gates (`tools/keel-check.ps1`, `tools/verify.ps1`, `tools/verify-ui.ps1`) are recorded at the bottom of this file when they finish. Build and test jobs were capped at 6 threads. UI tests ran offscreen.
