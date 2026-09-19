# SOLID & modularity audit — TripPlanner (GLM)

Scope: whole tree read statically; every claim carries a real `path:line`. Docs (CLAUDE.md, briefs) were used only as orientation; all findings were verified in code.

---

## Part 1 — SOLID findings

### 1. `AssetChannel` is a god class — **SRP, blocker**

`host/AssetChannel.h` (~455 lines) + `host/AssetChannel.cpp` (2196 lines) hold, in one class:

- seven descriptor-driven domains: day-identity, occasions/diary, group check-ins, packing, memories, artwork postcard, captions;
- the login pool (`AssetLoginPool`), reply routing (`AssetReplyRouter`), a serial job queue (`pump()`, `finishChain()`, `onEnsureFinished()` — `AssetChannel.cpp:1202-1216`);
- two poll timers, scratch/last-good persistence per domain, and an auth/login continuation (D-16 handling).

The interleaving is visible in `resetPipeline()` (`AssetChannel.cpp:1164-1189`): one function hand-clears fourteen members spanning four domains — `m_runningOccasionLabel`, `m_dayId`, `m_subjectKey`, `m_role`, `m_dayOccasionKeys`, `m_dayOccasionKeyByLabel`, `m_subjectCollection` (artwork), `m_ensure.endPoll()` (occasions), `endCaptionPoll()` (captions) — and it must grow again with every added asset type. The class has 24 `load/persist/list/apply/finish/ensure/refresh` methods (`grep -c` over `host/AssetChannel.cpp`), one family per domain, all sharing one `m_*` state namespace.

**What it hurts:** each new asset type (walks → checkins → packing → memories, waves 8–15) extended the same header, the same reset, the same pump; any domain's test must construct the whole channel; a bug in the caption poll is reachable only by reading a 2200-line file.

**Smallest structural fix:** the descriptor seam already exists (`host/AssetDescriptor.h`, `ArtworkSession::channel(const AssetDescriptor&)` — `host/ArtworkSession.h:41`). The missing boundary is per-domain *state*: one small `DomainChannel` object per descriptor (identity / occasion / group / pack / memories / artwork / caption) owning its scratch, last-good, and poll, with `AssetChannel` reduced to the thin scheduler it claims to be (job queue + auth pool + transport). This is a type/ownership boundary, not a guard.

### 2. `MemoriesViewModel` is a god ViewModel — **SRP, blocker (high)**

`client/memories/MemoriesViewModel.h` declares **51 Q_PROPERTYs**; `MemoriesViewModel.cpp` is 948 lines with ~70 methods mixing five responsibilities:

- four overlay state machines — trash, confirm, tray, search (`openTrash/closeTrash :475-482`, `openConfirm/closeConfirm :489-495`, `openTray/closeTray :590-602`, `openSearch/closeSearch :610-618`);
- face enrollment (`enrollPerson :509/:524`, `confirmMatch :537`, `findPerson :550`, `clearFind :583`);
- screening policy (`shareDayEnabled :375` reads `ScreeningService::ready()`, `shareDayBlockedLine :384`);
- capture/index wiring (`setIndex :166`, `setFaceIndex :174`, `setCapture :182`, plus a remote-ingest slot connected in `app/SessionAttach.cpp:80-92`);
- ~25 UI label getters in one block (`emptyLine :262` … `pickerFallbackLine :398`).

**What it hurts:** every one of the five features edits the same file; the label strings entangle UI copy (word-budget gate) with selection logic; a 51-`NOTIFY` surface makes repaint flow untrackable.

**Smallest structural fix:** extract the four overlays into one small `MemoryOverlayState` QObject (one property each: open/closed + selection) and move the label strings into a prompts struct — the pattern already exists in the tree as `client/screening/ScreenPrompts.cpp/.h`.

### 3. The QML-singleton `create()` shape is copied 11 times, and the attach hook 7 times — **DRY, high**

`static X *instance = nullptr;` bodies: `client/DestinationModel.cpp:39`, `client/PackViewModel.cpp:215`, `client/PortsViewModel.cpp:128`, `client/money/money_view_model.cpp:30`, `client/CurrencyConverterService.cpp:11`, `client/FrameViewModel.cpp:34`, `client/prepare/PrepareViewModel.cpp:82`, `client/pack/PortClimateAdvisoryService.cpp:11`, `client/pack/LuggageBalanceCalculator.cpp:15`, `client/memories/MemoriesViewModel.cpp:145`, `client/screening/ScreeningViewModel.cpp:86`.

`X::CreateAttach g_createAttach = nullptr;` file-scope hooks: `client/PackViewModel.cpp:11`, `client/PortsViewModel.cpp:13`, `client/FrameViewModel.cpp:7`, `client/memories/MemoriesViewModel.cpp:21`, `client/screening/ScreeningViewModel.cpp:12`, `features/leave-by/LeaveByViewModel.cpp:201`, `features/today/TodayViewModel.cpp:167`.

Every body repeats the same four steps (null-check, static, construct + attach, `QQmlEngine::setObjectOwnership(CppOwnership)`). The two legitimate shapes — cached singleton with CppOwnership (Ports/Pack/Memories) vs fresh instance per engine (Today/LeaveBy, deliberately, per the wave-16 ruling) — are encoded only in prose. One divergence already produced a real bug (Ports re-allocating per call).

**Smallest structural fix:** one free function `template<class T> T *qmlSingleton(QQmlEngine*)` and one `qmlFreshInstance<T>()` beside it, so the shape is named in code and the eleventh copy cannot drift.

### 4. `ArtworkSession::attachTo` is seven hand-written overloads over six globals — **OCP/DIP, high**

`host/ArtworkSession.h:45-54` declares overloads for Today, LeaveBy, Ports, Pack, Memories, Frame, Screening. The implementation (`app/SessionAttach.cpp:13-19`) keeps six file-scope `QPointer` globals (`g_session, g_leaveBy, g_ports, g_pack, g_memories, g_frame`) plus a `QMetaObject::Connection`, and five `point*At()` free functions (`:22-64`). Adding a screen touches three files (the ViewModel's own `create`, `ArtworkSession.h`, `SessionAttach.cpp`).

**Smallest structural fix:** a two-method interface, e.g. `ISessionAttachable { attachSession(ArtworkSession*); detachSession(); }`, implemented by each ViewModel and held in one `QVector<ISessionAttachable*>` by the session. Deletes all overloads, all `point*At` copies, and the willDestroy fan-out (`onSessionWillDestroy :96-104`) while keeping the K26 property that no process singleton owns the wiring.

### 5. Production screening dependency smuggled through a mutable global — **DIP, medium**

`client/memories/MemoriesViewModel.cpp:22` (`const ScreeningService *g_productionScreening = nullptr;`), consumed at `:148` inside `create()`, set from `app/main.cpp:188`. The dependency order (main must set the global before QML instantiates Memories) is enforced by nothing. `CaptureController::instance()` (`client/capture/CaptureController.h:40`) is the same service-locator shape.

**Smallest structural fix:** route the service through the attach seam that already exists (`ArtworkSession::attachTo(ScreeningViewModel*)`, `app/SessionAttach.cpp:186-195` already wires the capture index) and delete the global.

### 6. `ScreenCategory` severity *is* the enum ordinal — **OCP, medium-low (documented, deliberate)**

`client/screening/ScreenVerdict.h:14-29` declares the seven categories worst-first; `ScreenVerdict.cpp:41` derives severity as `kScreenCategoryCount - 1 - static_cast<int>(category)`. Inserting a category mid-enum silently re-ranks every stored verdict (tokens are persisted; severity is re-derived at load — `ScreenVerdict.cpp:8,62`). The header comments the contract, but nothing structural pins it.

**Smallest structural fix:** a test (or `static_assert`) asserting the token table order equals the enum declaration order, so any reorder fails the client gate instead of shipping a new ranking.

### 7. Stringly-typed channel states — **primitive obsession, low**

`features/today/TodayViewModel.h:194` (`m_artworkState{QStringLiteral("idle")}`); `QString occasionState()/packState()/shareOutcome()` returns across `host/DayTripRepository.h:90,105,115` and `ITripRepository`. States compare by literal across layers.

**Smallest structural fix:** a `ChannelState` enum + one formatter, held in `kit/`, with the Q_PROPERTY still a string for QML.

### Passes (contrast cases — these are the seams done right)

- `kit/TimeDomain.h:21-32` — one home for ship-time parse/format; consumed by `features/leave-by/LeaveByEngine.cpp:106-169` and `host/DayTripRepository.cpp:57-63`.
- `host/pb_hooks/after_write_lib.js` (697 lines) — large but every function is a small named check routed by the `AFTER_WRITE` table (`host/pb_hooks/catalog.js`) through `dispatch/after_write.js`; the seam exists, so size is cohesion, not interleaving.
- `host/pb_hooks/caption_lib.js` (929 lines) — a lib of small pure helpers (`slugPart :67`, `seasonFromDate :122`, `placeTokens :170`…), each with one job.
- `host/pb_hooks/collection_rules.js` + `pipeline/contract.js` — data-driven engines; tables, not branches.
- `kit/DayIdentityProject.cpp:240` — `trips.ship` read deliberately dropped after migration 021 (the wave-20 I-1 fix is in the tree, contradicting any stale doc note).
- `hash_lib.js`, `atomicfile` (tmp-then-rename lives once in `kit/vendor/core-kernel/kvp/core/atomicfile.cpp:36-46`; `client/JsonFileStore.cpp:7` delegates) — copied-logic cleanup already landed.

---

## Part 2 — Modularity seams

### Bolted-in numbers

| Finding | Site | Note |
|---|---|---|
| Inline `60000` occasion-refresh fallback | `host/AssetChannel.cpp:733` | Duplicates `kDefaultOccasionRefreshMs = 60000` (`host/DayTripRepository.cpp:20`) and sits beside `kDefaultGroupRefreshMs = 15000` (`:23`). Two homes for one default; the descriptor `refreshMs` override (`AssetChannel.cpp:189-190`, `DayTripRepository.cpp:120-135`) should own it. Fix: name it once in `AssetDescriptor.h` and have both sides read it. |
| `kMaxHammingDistance = 64` | `client/capture/DuplicateGrouper.cpp:51` (used `:115`) | Measured limit, named, commented — **not** a violation. |
| Video cadence `kEarlyStepMs/kLateStepMs/kCadenceTurnoverMs/kMaxDurationMs` | `client/screening/VideoSampler.h:19-27` | Named constexpr — pass. |
| Tier-0 panel-size table | `client/screening/MetadataScreenRule.cpp:20-23` | Static curated table in code; the tree's own convention for curated data is a twinned pack under `kit/data/*/packs/`, but migrating 7 rows buys little. Optional. |
| Escape clock defaults (08:00 / 16:30) | `host/pb_hooks/timeline_pack.js:26,57` | Generated twin, gated by the pack sync — data, not code. Pass. |

### Copied logic

1. The 11 singleton `create()` bodies and 7 `g_createAttach` hooks (finding 3 above) — the largest literal copy in the client.
2. The five `point*At()` functions + will-destroy fan-out in `app/SessionAttach.cpp:22-64,96-104` — same wiring shape five times (finding 4).

### God files (measured, >500 lines, with verdicts)

| File | Lines | Verdict |
|---|---|---|
| `host/AssetChannel.cpp` | 2196 | **Blocker** — finding 1. |
| `client/memories/MemoriesViewModel.cpp` | 948 | **Blocker** — finding 2. |
| `host/pb_hooks/caption_lib.js` | 929 | Pass (pure helpers). |
| `client/capture/CaptureIndex.cpp` | 903 | Pass (single responsibility: one index of captures). |
| `features/today/TodayViewModel.cpp` | 832 | Acceptable — screen-scoped, but it owns both channels' wiring + poll timer (`syncPollTimer/onPollTimeout`) that a `TodayArtworkController` could hold. Low priority. |
| `features/leave-by/LeaveByViewModel.cpp` | 799 | Acceptable (same shape as Today). |
| `host/pb_hooks/entry_rules_lib.js` | 760 | Pass (rule evaluation, table-driven). |
| `host/pb_hooks/packing_stages.js` | 689 | Pass (stage data/logic per Brief 07). |
| `host/pb_hooks/after_write_lib.js` | 697 | Pass — routed checks (contrast case). |
| `host/ArtworkEnsure.cpp` | 629 | Acceptable — occasion-list engine, single job. |
| `host/pb_hooks/routes_lib.js` | 618 | Pass (route registration). |
| `host/pb_hooks/scope_lib.js` | 588 | Pass (Plane 1 only, per design). |
| `host/DayTripRepository.cpp` | 703 | Acceptable — its two timers (`m_occasionRefresh`, `m_groupRefresh`, `DayTripRepository.h:177-183`) are documented as deliberate (K24/K25); note only: two polling homes exist (repository re-list + ViewModel artwork poll). |

### Duplicate defaults / two homes

- Occasion refresh default: `AssetChannel.cpp:733` vs `DayTripRepository.cpp:20` (above).
- No other two-home default found: `writeJsonAtomic` (tmp-then-rename) has one home in core-kernel; sha256 has `host/pb_hooks/hash_lib.js`; the `60000` fallback is the single survivor of that cleanup class.

---

## Priority order

1. **AssetChannel** per-domain channel split (blocker).
2. **MemoriesViewModel** overlay + prompts extraction (blocker).
3. `qmlSingleton<T>()` / `qmlFreshInstance<T>()` replacing the 11 copies (high).
4. `ISessionAttachable` replacing the seven overloads and six globals (high).
5. Delete `g_productionScreening` via the attach seam (medium).
6. Name the `60000` default once in `AssetDescriptor.h` (medium).
7. Enum-order pin test for `ScreenCategory` (medium-low).
8. `ChannelState` enum for stringly states (low).
