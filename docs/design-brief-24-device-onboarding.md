# Design: Brief 24 — Device Onboarding & Invite Code Redemption

| Field | Value |
|---|---|
| **Document** | Product spec for Build Brief 24 — Device Onboarding & Invite Code Redemption |
| **Project** | TripPlanner — Android + Windows (Qt/QML/C++), PocketBase, offline-first |
| **Author** | TripPlanner design (for Kelby) |
| **Date** | 2026-09-10 |
| **Status** | Draft (rev 1) |
| **Depends on** | `DeviceRegisterChannel` (`host/DeviceRegisterChannel.h`), `SyncPullChannel` (`host/SyncPullChannel.h`), `host/pb_hooks/invite_lib.js`, `app-spec.md` §3.5, §5.2, §15 (A01), `AppFrame.qml`. |
| **Immediate use** | Client first-run gate on fresh phone installs for Kelby, Jill, Clint, Dawnell; automated headless bootstrap via CLI and environment. |
| **Generation host** | None. Calls PocketBase backend route `POST /api/tp/register`. |
| **Numbering** | This brief is **24**. Cross-brief references use the full form, for example **Brief 16 K15** or **Brief 06b K17**. |

This document locks Device Onboarding & Invite Code Redemption as a product. The K table and the PR Plan are the contract. The PR Plan is **Proposed. Not locked for execution.**

---

## Overview

When the four travelers (Kelby, Jill, Clint, Dawnell) install TripPlanner on their phones or Windows laptops, the application must pair their physical device with their traveler identity on the trip server. There are no passwords in TripPlanner (`app-spec.md` §16). Instead, access is granted via a single-use trip invite code redeemed against the PocketBase backend (`POST /api/tp/register`).

Per `app-spec.md` §3.5 and `host/pb_hooks/invite_lib.js`, **the invite code is four words from the EFF short list** (e.g. `river · nacho · gulp · plywood`), separated by hyphens (`river-nacho-gulp-plywood`).

The underlying network channel is already implemented in `host/DeviceRegisterChannel.{h,cpp}`:
- It formats the registration payload (`{code, label, platform}`).
- It sends the asynchronous POST request via `IAssetTransport`.
- On 200 OK, it extracts `device` and `user` record IDs and stores them in persistent `QSettings` (`tp_device_id`, `tp_user_id`).

What is missing is the client first-run experience:
1. **First-run detection:** Determining whether the client has an active registered device identity upon launch (`tp_device_id` and `tp_user_id` in `QSettings`).
2. **Onboarding UI:** When unregistered, presenting a welcoming, friction-free overlay (`OnboardingOverlay.qml`) that guides the traveler to enter the 4-word invite phrase.
3. **Headless / Automated Bootstrap:** Allowing automated tests and developer workstations to redeem invite codes headlessly via `--invite <code>` CLI argument or `TP_INVITE_CODE` environment variable without UI interaction.
4. **Resilient Error Presentation:** Clear, honest feedback from `app-spec.md` §3.5 for invalid codes, already-redeemed codes, and offline connectivity gaps.
5. **Seamless Shell Transition:** Instantly unlocking the main app shell upon successful registration, persisting credentials, and immediately initiating the initial trip sync pull (`SyncPullChannel::pull()`).

---

## Background and motivation

### Who it is for, and when it appears

This brief serves the first-run installation on all four travelers' personal devices:
- Android phones (Kelby, Jill, Clint, Dawnell).
- Windows testing machines and laptops.

On first launch after a fresh install, or when storage is wiped, the app starts with empty settings. Without an invite redemption UI, the app either crashes on missing credentials, attempts unauthenticated sync, or requires manual developer editing of system registry / preferences.

### Current state

| Component | State in Repository |
|---|---|
| `DeviceRegisterChannel` | Complete in `host/DeviceRegisterChannel.{h,cpp}`. Implements `registerDevice(code, label, platform)`. Tested in `host/tests/tst_device_register.cpp`. |
| Backend Endpoint | `POST /api/tp/register` implemented in `host/pb_hooks/routes_lib.js:168–191` and `invite_lib.js:127–157`. Validates 4-word EFF code, verifies `redeemed == false`, creates device row, and returns `{device, user}`. **Constraint:** The backend strictly checks `DEVICE_PLATFORMS = ["android", "desktop", "camera", "other"]`. Passing capitalized `"Android"` or `"Windows"` returns a 400 Bad Request! Platform strings must be lowercase. |
| `QSettings` Keys | `tp_device_id` (PocketBase device record id), `tp_user_id` (PocketBase user record id). |
| Headless Seam | `DeviceRegisterChannel` reads `qgetenv("TP_INVITE_CODE")` if code parameter is empty. |
| `AppFrame.qml` | Loads tabs directly. Has no awareness of onboarding status; assumes repository and session are pre-authenticated. |
| `app-spec.md` §3.5 | "No password. Device registration only." Invite codes are four words from the EFF short list, one-use, no expiry. |
| Word budget | Enforced globally by `client/tools/word_budget_check.py` (`CHROME_BUDGET = 23`, `LITERAL_WORD_CAP = 12`). Ephemeral onboarding binds must be declared in `ALLOWED`, and static QML literals kept out of scanned chrome. |

### Pain this brief closes

1. **Broken first-run on real phones:** Without onboarding UI, shipping an APK to Jill, Clint, or Dawnell results in an un-synced app that cannot identify them.
2. **Manual developer setup:** Developers currently have to inject environment variables or manipulate `QSettings` manually to test device synchronization.
3. **Cryptic network failures:** If an invite code is mistyped or reused, the user must receive clear, actionable feedback rather than an endless spinner or generic HTTP error.
4. **App restart friction:** Successful redemption must immediately boot into the Today screen and trigger background sync without demanding a manual app restart.

### What this is not

- Not an email/password login screen or OAuth identity provider.
- Not a user profile editor or avatar selector (Scope A / traveler identity is provisioned server-side by the invite).
- Not a trip switcher (trips are scoped to the redeemed invite).
- Not a replacement for `DeviceRegisterChannel`.

---

## Goals and non-goals

### Goals

1. **First-Run State Engine (`OnboardingViewModel`):** Detect whether `tp_device_id` and `tp_user_id` are set. Expose `isOnboarded`, `inFlight`, `errorMessage`, and `redeemCode(code)` to QML.
2. **Onboarding UI Overlay (`OnboardingOverlay.qml`):** Clean, elegant full-screen overlay loaded by `AppFrame.qml` when `!isOnboarded`.
3. **4-Word EFF Code Input Ergonomics:** Single-field or 4-box word entry with whitespace/hyphen normalization (`river nacho gulp plywood` -> `river-nacho-gulp-plywood`), auto-lowercasing, and clipboard paste support.
4. **Headless Bootstrap:** Support `--invite <CODE>` command-line argument and `TP_INVITE_CODE` environment variable for automated testing and CI.
5. **Compliant Platform Telemetry:** Automatically gather OS platform mapped strictly to backend enum (`"android"`, `"desktop"`, or `"other"`) and device host/model name for registration metadata.
6. **Graceful Error Handling:** Exact UI error states from `app-spec.md` §3.5:
   - Unknown code (HTTP 400): "We do not know that code. Check each word."
   - Already redeemed (HTTP 400): "That code was already used."
   - Offline / connection error (HTTP timeout / network unreachable): "No connection. Check Wi-Fi or cellular." with retry action.
7. **Post-Registration Transition:** Dismiss overlay with fade animation, trigger `onRegistered` continuation, and execute initial `SyncPullChannel::pull()`.
8. **Word Budget Compliance:** Keep standing chrome words within limits, declaring any bound properties in `client/tools/word_budget_check.py`.

### Non-goals

- No guest or unauthenticated browse mode; TripPlanner requires device pairing.
- No self-service invite generation from within this client screen (invites are issued by trip owner).
- No QR code scanner in v1 (camera subsystem is reserved for Memories / Capture).
- No biometric lock (FaceID/fingerprint) integration in v1.

---

## Key Decisions

| # | Decision | Rationale |
|---|---|---|
| **K1** | **First-run detection checks persistent `QSettings` (`tp_device_id` + `tp_user_id`).** The app is considered onboarded iff both settings exist and are non-empty. | Matches `DeviceRegisterChannel::finish()` persistence contract. Offline restarts retain device pairing without network verification. |
| **K2** | **Full-screen blocking overlay (`OnboardingOverlay.qml`) in `AppFrame.qml`.** When `!Onboarding.isOnboarded`, the overlay sits at `z: 100` covering navigation and tabs until redemption succeeds. | Prevents travelers from interacting with empty un-synced stores or triggering unauthenticated network push calls. |
| **K3** | **4-Word EFF input with automatic whitespace and hyphen normalization.** Replaces spaces with hyphens, trims, and lowercases to match `invite_lib.js:normalizeCode()`. | Per `app-spec.md` §3.5, invite codes are 4 EFF short words (e.g. `river-nacho-gulp-plywood`). Travelers typing spaces, hyphens, or uppercase must succeed without friction. |
| **K4** | **Platform mapping strictly conforms to backend enum `["android", "desktop", "camera", "other"]`.** C++ determines platform via compile macros (`Q_OS_ANDROID` -> `"android"`, `Q_OS_WIN` -> `"desktop"`, else `"other"`). Label defaults to host/model name. | The backend rejects `"Android"` or `"Windows"` with HTTP 400. Strict adherence to `invite_lib.js:DEVICE_PLATFORMS` is mandatory. |
| **K5** | **Headless bootstrap priority: CLI `--invite` > Environment `TP_INVITE_CODE` > UI.** If a valid code is passed headlessly, `OnboardingViewModel` initiates registration immediately on startup without rendering the input overlay. | Essential for automated smoke tests, test benches, and developer bootstrap. |
| **K6** | **Explicit offline retry state.** If registration fails due to network absence, display a distinct warning banner: "No connection. Check Wi-Fi or cellular." Provide a retry button. | Travelers boarding a ship or landing at a foreign airport may open the app before establishing internet connectivity. |
| **K7** | **Honest error messages adhering to `app-spec.md` §3.5.** Unknown code: "We do not know that code. Check each word." Already redeemed: "That code was already used." Short input: "Enter all 4 words of your invite code." | Strictly follows `app-spec.md` §3.5 copy contract and §5.1 honesty rules. |
| **K8** | **One-way state transition without application restart.** Upon 200 OK, `Onboarding.isOnboarded` flips to `true`, the overlay plays a 300 ms fade-out animation, and `AppFrame` reveals the active destination (`today`). | Restarting the mobile app after entering a code creates a disjointed user experience. |
| **K9** | **Trigger immediate initial sync pull upon redemption.** The registration success callback calls `SyncPullChannel::pull()` to immediately populate calendar, pack, and ports data. | The traveler enters their code expecting to see their trip immediately. |
| **K10** | **Word budget adherence:** Onboarding overlay is an unauthenticated bootstrap view; its bound properties are declared in `client/tools/word_budget_check.py` (`ALLOWED`), maintaining total standing chrome $\le 23$. | Clean, confident typography adhering to the design system. |

---

## Detailed Design & Architecture

### 1. State Machine & Lifecycle

```
                 [ App Launch ]
                       │
             QSettings has credentials?
              /                  \
          (YES)                  (NO)
            │                      │
     [ Main App Shell ]   Check CLI / Env Code
    (Today / Ports / ...)  /                  \
                        (Found)             (Empty)
                          │                    │
                    Headless POST      [ OnboardingOverlay ]
                    /           \      User enters 4 words
                (200 OK)      (Error)          │
                   │             │       [ Tap Join Trip ]
                   │      Show Overlay         │
                   │      with Error     POST /api/tp/register
                   │                           │
                   │               ┌───────────┴───────────┐
                   │            (200 OK)                (Error)
                   │               │                       │
                   │      Store in QSettings       Display Error
                   │      Trigger SyncPull::pull   (Check words / Used / Offline)
                   │      Fade-out Overlay                 │
                   └───────────────►───────────────────────┘
```

### 2. UI Layout (`OnboardingOverlay.qml`)

```
┌────────────────────────────────────────────────────────┐
│                                                        │
│                                                        │
│                         ⚓                              │
│                    TRIPPLANNER                         │
│                                                        │
│        Enter 4-word trip invite code                   │
│                                                        │
│        ┌──────────────────────────────────────┐        │
│        │  river · nacho · gulp · plywood      │        │  <- Monospace / Pill input
│        └──────────────────────────────────────┘        │
│                                                        │
│        [              JOIN TRIP               ]        │  <- 56 dp tall, Skin.ink/navy
│                                                        │
│        ⚠ We do not know that code. Check words.        │  <- Visible only on error
│                                                        │
│                                                        │
│                                                        │
│  Norwegian Escape · 2026-09-26                         │
└────────────────────────────────────────────────────────┘
```

### 3. ViewModel Specification (`OnboardingViewModel`)

`OnboardingViewModel` bridges `DeviceRegisterChannel` to QML and the application lifecycle.

```cpp
class OnboardingViewModel : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool isOnboarded READ isOnboarded NOTIFY isOnboardedChanged)
    Q_PROPERTY(bool inFlight READ inFlight NOTIFY inFlightChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(QString deviceLabel READ deviceLabel WRITE setDeviceLabel NOTIFY deviceLabelChanged)

public:
    explicit OnboardingViewModel(DeviceRegisterChannel &channel, QObject *parent = nullptr);

    bool isOnboarded() const;
    bool inFlight() const;
    QString errorMessage() const;
    QString deviceLabel() const;
    void setDeviceLabel(const QString &label);

    /// Normalizes input (trims, converts spaces to hyphens, lowercases) and invokes
    /// DeviceRegisterChannel with platform strictly in {"android", "desktop", "other"}.
    Q_INVOKABLE void redeemCode(const QString &code);
    Q_INVOKABLE void retry();

    /// Called by main.cpp for headless bootstrap via --invite or TP_INVITE_CODE.
    bool processHeadlessBootstrap(const QString &cliCode = QString());

signals:
    void isOnboardedChanged();
    void inFlightChanged();
    void errorMessageChanged();
    void deviceLabelChanged();
    void registrationSucceeded();

private:
    void handleRegistrationSuccess();
    void handleRegistrationFailure(const QString &error);
    static QString detectPlatform();

    DeviceRegisterChannel &m_channel;
    QString m_lastCode;
    QString m_deviceLabel;
    QString m_errorMessage;
    bool m_isOnboarded{false};
};
```

### 4. Error Presentation Contract

| Server Response / State | UI Error Message | Action / Remedy |
|---|---|---|
| HTTP 400 (`no invite carries that code`) | `We do not know that code. Check each word.` | Retains text, highlights box for correction. |
| HTTP 400 (`already been redeemed`) | `That code was already used.` | Informs user; suggests asking trip organizer for fresh invite. |
| Network Timeout / Unreachable | `No connection. Check Wi-Fi or cellular.` | Shows `[ Try Again ]` button; retains entered code. |
| Incomplete Input (< 4 words) | `Enter all 4 words of your invite code` | Disables `[ Join Trip ]` button until 4 words entered. |

---

## PR Plan

The implementation is broken down into three verified pull requests:

```
┌─────────────────────────────────────────────────────────┐
│ PR 1: C++ OnboardingViewModel & Headless Bootstrap     │
│ - Implement OnboardingViewModel wrapping RegisterChannel│
│ - Strict platform enum mapping ("android", "desktop")   │
│ - QSettings check and headless CLI/env code parsing     │
│ - Full unit test suite (tst_onboarding_vm)              │
└────────────────────────────┬────────────────────────────┘
                             │
┌────────────────────────────▼────────────────────────────┐
│ PR 2: QML OnboardingOverlay & 4-Word Input Box          │
│ - OnboardingOverlay.qml under app/qml/onboarding/       │
│ - InvitePhraseInput.qml supporting space/hyphen/paste   │
│ - Responsive error presentation and button states       │
└────────────────────────────┬────────────────────────────┘
                             │
┌────────────────────────────▼────────────────────────────┐
│ PR 3: AppFrame Integration & Post-Sync Handshake        │
│ - Wire overlay into AppFrame.qml with z: 100 gating     │
│ - Wire onRegistered callback to trigger SyncPull::pull()│
│ - Register binds in word_budget_check.py (pass CHROME)  │
└─────────────────────────────────────────────────────────┘
```

### PR 1: C++ OnboardingViewModel & Headless Bootstrap

- **Files to create/touch:**
  - `client/OnboardingViewModel.h` (new)
  - `client/OnboardingViewModel.cpp` (new)
  - `client/CMakeLists.txt`
  - `client/tests/tst_onboarding_vm.cpp` (new)
  - `client/tests/CMakeLists.txt`
  - `app/main.cpp` (parse `--invite` CLI argument)
- **Scope:**
  - Implement `OnboardingViewModel` with persistent `QSettings` checks (`tp_device_id`, `tp_user_id`).
  - Strict platform detection mapping (`Q_OS_ANDROID` -> `"android"`, `Q_OS_WIN` -> `"desktop"`, else `"other"`), ensuring backend `invite_lib.js:DEVICE_PLATFORMS` compliance.
  - Bridge to `DeviceRegisterChannel::registerDevice()`.
  - Implement `processHeadlessBootstrap()` reading CLI argument or `TP_INVITE_CODE`.
- **Unit Tests:**
  - `testInitialUnboardedState()`: Empty settings return `isOnboarded() == false`.
  - `testPreExistingCredentials()`: Populated `tp_device_id` and `tp_user_id` return `isOnboarded() == true`.
  - `testSuccessfulRedemption()`: Calling `redeemCode("river-nacho-gulp-plywood")` triggers channel with platform `"android"` or `"desktop"`, handles 200, updates `isOnboarded` to true, and emits `registrationSucceeded`.
  - `testErrorTransformations()`: Maps backend errors to `app-spec.md` §3.5 copy ("We do not know that code. Check each word.", "That code was already used.").
  - `testCodeNormalization()`: Verifies `river nacho gulp plywood` is converted to `river-nacho-gulp-plywood`.
  - `testHeadlessBootstrap()`: Passing CLI argument executes registration without UI invocation.

### PR 2: QML OnboardingOverlay & 4-Word Input Box

- **Files to create/touch:**
  - `app/qml/onboarding/OnboardingOverlay.qml` (new - isolated directory keeping standing chrome count clean)
  - `app/qml/onboarding/InvitePhraseInput.qml` (new)
  - `app/CMakeLists.txt`
- **Scope:**
  - Implement full-screen overlay matching design system (`Skin.kraft` / `Skin.navy`).
  - 4-word phrase input field:
    - Normalizes space separation and hyphens.
    - Lowers case automatically.
    - Handles paste events (e.g. pasting "river · nacho · gulp · plywood" fills cleanly).
  - Primary "Join Trip" button (56 dp height, disabled until 4 words entered).
  - Terse error status label below button matching spec copy.

### PR 3: AppFrame Integration & Post-Sync Handshake

- **Files to touch:**
  - `app/qml/AppFrame.qml` (mount `OnboardingOverlay` above page loader at `z: 100`)
  - `host/ArtworkSession.cpp` / `TodayViewModel.cpp` (coordinate sync initialization)
  - `client/tools/word_budget_check.py` (register `Onboarding.*` under `ALLOWED`)
- **Scope:**
  - Mount `OnboardingOverlay` in `AppFrame.qml` with visibility bound to `!Onboarding.isOnboarded`.
  - On `registrationSucceeded`, trigger smooth fade-out (300 ms).
  - Immediately invoke `SyncPullChannel::pull()` to populate initial trip records.
  - Run `word_budget_check.py` to ensure word budget stays within `CHROME_BUDGET = 23`.

---

## Verification Evidence & Quality Gates

1. **Automated Unit Tests:**
   ```bash
   ctest --output-on-failure -R "tst_onboarding_vm|tst_device_register|tst_sync_pull_channel"
   ```
2. **Headless Bootstrap Verification:**
   ```bash
   ./build/bin/TripPlanner --invite river-nacho-gulp-plywood
   ```
   Verify application registers, writes `QSettings` (`tp_device_id`, `tp_user_id`), and starts directly on Today tab.
3. **Word Budget Gate:**
   ```bash
   python client/tools/word_budget_check.py
   ```
   Must output `PASS word-budget` with total words $\le 23$.
4. **Interactive Error Verification:**
   - Launch app on fresh profile without arguments.
   - Verify `OnboardingOverlay` appears.
   - Enter invalid code `bad-code-four-words` -> Verify "We do not know that code. Check each word." displays.
   - Enter valid code -> Verify overlay fades out and Today screen loads with active trip data.
