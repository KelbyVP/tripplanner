# Code Review Summary

Scope: all changes since yesterday (2026-09-11). Commits reviewed:

```
e978721 Brief 22 PR 1: Prepare view routing, readiness overlay, and shell container
e38062c Brief 22 PR 2: Expose LuggageCalc, ClimateAdvisory, and Prepare QML singletons
d85327a Brief 24 PR 1: OnboardingViewModel core and test suite
5a174a5 Brief 24 PR 1: Fix whitespace normalization and error translation regex
6fde751 Brief 24: Fix whitespace normalization and error translation in OnboardingViewModel
```

Files: 21 changed, +843 / -24.

---

## Critical

### C1. `Pack.isEmpty` binds to a property that does not exist
`client/qml/prepare/PrepareScreen.qml` line 9 reads `Pack.isEmpty`, but the `Prepare` singleton
(`client/prepare/PrepareViewModel`) defines only `emptyLine` — no `isEmpty` property or accessor
exists. This is a dangling QML binding: it will emit a QML runtime warning, `showingEmpty` stays
`false`, and the empty-state copy never becomes live.

Verify with a repo-wide grep for `isEmpty` under `client/prepare` — it is absent. The `emptyLine`
accessor and the `word_budget_check.py` whitelist for `Prepare.emptyLine` are wired, but the
`isEmpty` half of the empty-state binding is missing.

Fix direction: add an `isEmpty` read-only property to `PrepareViewModel` (with NOTIFY) or replace
the `Pack.isEmpty` binding with a check against the requirement model's row count.

---

## Should fix

### S1. In-flight guard silently swallows retries (`host`)
`DeviceRegisterChannel::registerDevice` (`host/DeviceRegisterChannel.cpp:29`) returns early when a
request is already in flight. `OnboardingViewModel::redeemCode` (`host/OnboardingViewModel.cpp`)
sets `m_lastCode` and calls `registerDevice` unconditionally. If a call is already in flight and
`redeemCode`/`retry` is invoked again, the channel drops it but the VM's `m_lastCode` was just
overwritten — the VM's recorded intent and the channel's actual state diverge with no signal to
the VM.

Fix direction: have `registerDevice` report whether it accepted the call, or have the VM check
`m_channel.inFlight()` before updating `m_lastCode`, or surface a "request ignored" state.

### S2. Invite-code normalization passes punctuation through
`normalized()` in `host/OnboardingViewModel.cpp` collapses all whitespace to `-` but preserves
non-space punctuation. The test asserts `"River,Nacho"` → `"river,nacho"` (comma kept). If codes
are 4 space-separated words, a stray comma/period in real input would be sent to the server and
fail redemption with a misleading "unknown/used" message. The two "fix whitespace normalization"
commits addressed whitespace; punctuation handling remains an untested edge.

Fix direction: decide whether punctuation is valid in a code; if not, strip or reject it, and
cover it in `testCodeNormalization`.

### S3. `--invite` argument path has no test coverage
`testHeadlessBootstrap` covers CLI-code-preferred-over-env and env-var fallback, but never
exercises `inviteFromArguments()` (`--invite <code>`). The most complex input-source precedence
branch is untested. Additionally, a trailing `--invite` with no value silently falls back to the
env var rather than erroring.

---

## Minor / design notes

### M1. `isOnboarded` has two sources of truth (`host`)
Loaded once in the constructor from QSettings, then updated in-memory by
`handleRegistrationSuccess`. The member flag and persisted settings can drift. Not a current
defect, but fragile; consider deriving `isOnboarded` from settings or centralizing state.

### M2. `--invite` empty-value indistinguishable from not-provided (`host`)
See S3. The fallback chain is reasonable but the empty case is ambiguous.

### M3. `PortClimate` CONSTANT MEMBER properties (`client/pack`)
`Q_PROPERTY(... MEMBER tempMinF CONSTANT)` etc. are fine for a by-value snapshot, but any future
mutation after `climateForPort()` returns won't re-notify. Acceptable for a value type; flagging
for awareness.

### M4. QML singleton factories hold process-lifetime statics (`client/pack`)
`LuggageCalc`, `ClimateAdvisory`, and `Prepare` all use `static` instance pointers with
`CppOwnership` (never deleted) and ignore the passed-in `engine`. Intended process-lifetime
singletons; every engine shares the first-created instance. Harmless for the app, but a second
engine or test that constructs its own gets the shared instance. Existing unit tests construct
objects directly and are unaffected.

### M5. Hard-coded cruise defaults in `LuggageBalanceCalculator` (`client/pack`)
The default constructor now always creates `checked` (23 kg / 3.5 tare) and `carryon`
(10 kg / 2.0 tare). The generic calculator is coupled to a specific cruise default; callers
building a non-cruise set must remember to override via `addBag` (which overwrites safely via
`m_bags.insert`).

### M6. `readiness` overlay ships as a placeholder (`client/qml`)
PR 2 renders only a "Readiness" card; the real readiness content (entry requirements, luggage)
is deferred to PR 3-5. The `emptyLine`/`isEmpty` wiring is ahead of the UI that uses it.

### M7. `readinessOpen` overlay flag not consumed beyond tab switch (`app/qml/AppFrame.qml`)
`--page readiness` drives `PrepareScreen.activeSubTab` via `frame.initialPage`; the
`readinessOpen` property and the shell `readiness` overlay are validated by `tst_shell.qml` but
`readinessOpen` is otherwise unused in QML.

---

## Build / structure notes

- `PrepareViewModel.cpp` moved from `TripPlannerClient` → `TripPlannerPack`; `trip_prepare_view_model`
  now links `TripPlannerPack` (which itself links `TripPlannerClient`). No cycle. The `Prepare`
  QML singleton now lives under the `TripPlanner.Pack` module. Consistent.
- `app/tests/qml/tst_shell.qml` and `kit/tests/tst_destination_catalogue.cpp` correctly updated
  for the new `readiness` overlay id and tab mapping.

---

## Verdict

| Severity | Count |
|----------|-------|
| Critical | 1 (C1) |
| Should fix | 3 (S1, S2, S3) |
| Minor | 7 (M1–M2, M3–M7) |

The build/CI and unit test suites were not executed during this review (per instruction to only
identify issues). C1 is the item to verify first — a single repo-wide grep confirms `isEmpty` is
absent from the `Prepare` singleton.
