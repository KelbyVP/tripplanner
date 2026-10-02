# drive-backup 07-client

Base: `origin/fix/video-imagereader-0629` (tip `b64d8bec` "Offer the Drive
backup choice on the Memories screen."), verified to contain `6bec8a4` "Decide
the per-traveler Drive backup in the client and send it from host." Worked
from a fresh detached worktree at `/tmp/opencode/wt-drive-client`; no branch
was cut from master. (The local branch name `fix/video-imagereader-0629` was
checked out in another worktree and diverged, so the commit was made detached
on the fetched tip and pushed with the refspec
`HEAD:fix/video-imagereader-0629`.)

## What changed

- `host/DriveUploadTransport.cpp` — `oauthClientId()` still reads
  `TP_GOOGLE_DRIVE_CLIENT_ID` and the environment still wins when it is set;
  when it is empty it now returns the Android OAuth client Kelby registered
  for `com.kelbyvp.tripplanner`, baked in as the default:
  `947896979289-nj6bifp5iv3lv3bobrpq5ikm535g8ma0.apps.googleusercontent.com`.
  It is a public installed-app client id, not a secret; no client secret was
  added anywhere. `consentUrl()` now carries the full installed-app contract:
  `client_id`, `response_type=code`, `scope=drive.file`, and `redirect_uri`
  `com.googleusercontent.apps.947896979289-nj6bifp5iv3lv3bobrpq5ikm535g8ma0:/oauth2redirect`
  (the effective client id reversed, per Google's installed-app convention).
  With the id always present, the unreachable `CLIENT_ID_ABSENT` branch in
  `consentUrl()` and the `CLIENT_ID_ABSENT` alternative in `putFile()`'s
  no-token path were removed; a send without a token is `no_token` and nothing
  else. No token is logged anywhere.
- `host/DriveUploadTransport.h` — doc comments updated to match: the baked
  default, the redirect contract, and `lastState()` losing
  `CLIENT_ID_ABSENT`.
- `app/android/AndroidManifest.xml` — added a `VIEW`/`DEFAULT`/`BROWSABLE`
  intent-filter with data scheme
  `com.googleusercontent.apps.947896979289-nj6bifp5iv3lv3bobrpq5ikm535g8ma0`
  so the consent page's redirect returns to the app. Package stays
  `com.kelbyvp.tripplanner`; the display name ("Are We There Yet") is
  unchanged.
- `host/tests/tst_drive_transport.cpp` (new) — the test proof the step
  requires, both ways: with the variable unset, `oauthClientId()` returns the
  baked registered id (unset no longer means `CLIENT_ID_ABSENT`); with it set,
  the environment value wins. It also pins `consentUrl()`'s four parameters in
  the unset case and that client id and redirect follow an environment
  override. Registered as `tst_drive_transport` in `host/tests/CMakeLists.txt`
  against `TripPlannerNetwork`.

There were no pre-existing tests asserting `CLIENT_ID_ABSENT` on the unset
environment to update — nothing in the tree referenced it — so the new test
carries the changed contract instead.

## Verification

- Configured with Qt 6.11.1 (`~/Qt/6.11.1/gcc_arm64`) in
  `/tmp/opencode/build-drive-client` and built every target: clean, only
  pre-existing deprecation warnings in unrelated files.
- `tst_drive_transport`: 6 passed, 0 failed.
- `ctest -R "tst_drive|tst_artwork_transport|tst_asset_login_pool"` and
  `ctest -R "tst_drive_backup|tst_drive_offer"`: all passed.

## Ship state

Committed as `3817f559` ("Bake in the registered Android Drive client and
return consent to the app.") and pushed only to
`refs/heads/fix/video-imagereader-0629` (`b64d8bec..3817f559`). No merge; no
push of master; not published.

FLEET_DONE
