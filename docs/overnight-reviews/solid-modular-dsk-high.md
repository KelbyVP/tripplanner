# SOLID & modularity audit — TripPlanner (DSK, high pass)

Scope: whole tree read statically; every claim carries a real `path:line` and a symbol, verified against file contents. Docs (briefs, CLAUDE.md) used only for orientation. Findings ranked blockers first.

---

## Part 1 — SOLID findings

### 1. `AssetChannel` is a god class — **SRP, blocker**

`host/AssetChannel.h` + `host/AssetChannel.cpp` (2196 lines) hold, in one class:

- seven descriptor-driven domains: day-identity, occasions/diary, group check-ins, packing, memories, artwork postcard, captions;
- the login continuation (D-16), reply routing (`m_router`), a serial job queue (`pump()` `AssetChannel.cpp:1184`, `finishChain()` `:1194`, `onEnsureFinished()` `:1200-1215`);
- poll timers and per-domain scratch/last-good state, all sharing one `m_*` namespace.

The interleaving is visible in `resetPipeline()` (`host/AssetChannel.cpp:1159-1182`): one function hand-clears seventeen members across four domains — `m_ensure.endPoll()` (occasions), `endCaptionPoll()` (captions), `m_runningOccasionLabel` (occasions), `m_dayId`, `m_subjectKey`, `m_subjectId`, `m_dayOccasionKeys`, `m_dayOccasionKeyByLabel`, `m_subjectCollection`, `m_role` (artwork), plus queue, generation, `m_lastError`, `m_cachedFileUrl`. Every new asset type must extend this one reset and the switch below.

`startJob()` dispatches by kind in a hard `switch` (`host/AssetChannel.cpp:1243-1264`): `case AssetJob::Kind::Primary / Prefetch / Occasion / PrefetchOccasionList / RetryPending` over the enum at `host/AssetDescriptor.h:18-19`. A new kind is a new `case` and a new reset member — classic **OCP** violation. The descriptor data-driven pattern exists elsewhere in the tree (see Part 2, pipeline), which makes this switch a regression from the tree's own best practice.

The vocabulary itself is a hand-rolled string table: `kIdle/kChecking/kFailed/kOffline/kPostcard/kRequesting/kReady/kEmpty/kNone/kLastGood/kLive` and observability `kLogLive/kLogCache/kLogIdle` all at `host/AssetChannel.cpp:19-35`, plus caption state literals compared inline in `captionInFlight`/`captionTerminal` (`:42-56`).

**What it hurts:** a bug in the caption poll is reachable only by reading a 2200-line file; any domain's test must construct the whole channel; each new asset type touches the same header, reset, and switch.

**Smallest structural fix:** the descriptor seam already exists (`AssetChannel::channel(const AssetDescriptor&)`). The missing boundary is per-domain **state**: one small `DomainChannel` object per descriptor owning its scratch, last-good, and poll, with `AssetChannel` reduced to the thin scheduler (queue + auth pool + transport). This is a type/ownership boundary, not a guard.

### 2. `MemoriesViewModel` is a god ViewModel — **SRP, blocker**

`client/memories/MemoriesViewModel.h` declares **51 Q_PROPERTYs** (grep-verified, `:91-141` and beyond); `MemoriesViewModel.cpp` is 948 lines mixing five responsibilities:

- four overlay state machines (trash, confirm, tray, search);
- face enrollment/person matching;
- screening policy (`shareDayEnabled`/`shareDayBlockedLine`);
- capture/index wiring plus a remote-ingest slot;
- ~25 label/`CONSTANT` string getters.

It is also the endpoint of a mutable global dependency chain: `g_productionScreening` at `client/memories/MemoriesViewModel.cpp:22`, consumed inside `create()` at `:148`, set only from `app/main.cpp:188`. Nothing enforces "main runs before QML instantiates Memories".

**Smallest structural fix:** extract the four overlays into one small `MemoryOverlayState` QObject and the label strings into a prompts struct (the tree already has the pattern: `client/screening/ScreenPrompts.cpp/.h`). Route the screening service through the attach seam instead of the global.

### 3. The QML-singleton `create()` shape is copied 11 times, and the attach hook 8 times — **DRY, high**

`static X *instance = nullptr;` bodies: `client/DestinationModel.cpp:39`, `client/PackViewModel.cpp:215`, `client/PortsViewModel.cpp:128`, `client/money/money_view_model.cpp:30`, `client/CurrencyConverterService.cpp:11`, `client/FrameViewModel.cpp:34`, `client/prepare/PrepareViewModel.cpp:82`, `client/pack/PortClimateAdvisoryService.cpp:11`, `client/pack/LuggageBalanceCalculator.cpp:15`, `client/memories/MemoriesViewModel.cpp:145`, `client/screening/ScreeningViewModel.cpp:86`.

`CreateAttach` file-scope globals: `client/PackViewModel.cpp:11`, `client/PortsViewModel.cpp:13`, `client/FrameViewModel.cpp:7`, `client/memories/MemoriesViewModel.cpp:21`, `client/screening/ScreeningViewModel.cpp:12`, `client/money/money_view_model.cpp:9` (`g_moneyAttach`), `client/prepare/PrepareViewModel.cpp:56` (`g_prepareAttach`), `client/PlanViewModel.cpp:50` (`g_attach`).

Every body repeats the same four steps (null-check, static, construct + attach, CppOwnership). The two legitimate shapes — cached singleton (Ports/Pack/Memories) vs fresh per engine (Today/LeaveBy) — are encoded only in prose.

**Smallest structural fix:** one free `template<class T> T *qmlSingleton(QQmlEngine*)` plus `qmlFreshInstance<T>()` beside it, so the shape is named in code.

### 4. `ArtworkSession::attachTo` is seven hand-written overloads — **OCP/DIP, high**

`app/main.cpp:200-206` wires all seven `setCreateAttach(&ArtworkSession::attachTo)`. The overload set and the six file-scope `QPointer` globals live in `host/ArtworkSession.h` + `app/SessionAttach.cpp`. Adding a screen touches three files (the ViewModel's `create`, `ArtworkSession.h`, `SessionAttach.cpp`).

**Smallest structural fix:** a two-method interface (`ISessionAttachable { attachSession(ArtworkSession*); detachSession(); }`) implemented by each ViewModel, held in one `QVector<ISessionAttachable*>` by the session. Deletes all overloads and the globals while keeping the K26 property.

### 5. Stringly-typed state crosses the QML boundary — **primitive obsession, high (QML-specific)**

The view re-derives state by parsing the painted string:

- `features/today/qml/TodayScreen.qml:105-109` — `Today.syncChip.indexOf("\u26A0")` / `"\u26C5"` picks the ToolTip by glyph codepoint. The producer `kit/SyncChip.cpp:18-31` already *knows* the enum (`SyncState` at `kit/SyncChip.h:6`); QML is coupled to two code-point literals. A glyph change must move two files.
- `features/leave-by/qml/LeaveByScreen.qml:266` — `LeaveBy.alarmState === "off-no-permission"` paired by convention with `client/LeaveByNotifier.cpp:18` `kOffNoPermission` (anonymous namespace, not shared). A rename in the notifier silently kills the banner.
- `features/leave-by/qml/LeaveByScreen.qml:114` — `LeaveBy.positionLabel !== "No fix"` vs `features/leave-by/LeaveByEngine.cpp:98` `"No fix"`. Same shape.
- Check-in verbs are stringly across four layers: `features/leave-by/qml/LeaveByScreen.qml:503-516` spells `verb: "heading_back"` etc. inline; `features/leave-by/GroupLine.cpp:60-69` `templateFor` matches them by literal; the server allows the same set in `host/pb_migrations/016_checkins.js:50`. A new verb requires coordinated edits in four places; a typo passes the ViewModel and paints nothing.

And two independent string→`SyncState` conversion tables for the same channel vocabulary: `host/DayTripRepository.cpp:71-82` `stateOf` maps `"checking"/"ready"/"offline"/"failed"`, while `kit/SyncChip.cpp:37-44` `diaryState` maps `"offline"/"failed"`. `SyncState` exists but the interfaces still speak raw strings produced by `host/AssetChannel.cpp:19-35`.

**Smallest structural fix:** a typed `ChannelState`/`SyncState` enum in `kit/` with one formatter; the Q_PROPERTY stays a string for QML but the view consumes a companion typed property (e.g. `syncFault`) instead of parsing glyphs, and the verbs become one shared enum/table.

### 6. `OccasionFilterService` is a keyword classifier with ordered string checks — **OCP, medium**

`features/today/OccasionFilterService.cpp:3-33` `categorize` walks `kind.contains("dining")`, `name.contains("tour")`, … in hard order; every new kind/name is a manual edit and ordering is semantic (critical wins, then dining…). `nextOccasion` compares HH:MM as strings (`:50-58`) — it only works because both sides are zero-padded fixed-width, bypassing the `TimeDomain` parse seam (`host/DayTripRepository.cpp:57-65`).

**Smallest structural fix:** a data table keyed by canonical kind tokens → `OccasionCategory` (new category = new row), and parse times through `TimeDomain::parseShipHhmm`.

### 7. `RouteMetricsService` is shipped-but-unwired and duplicates the engine — **DRY, medium**

`features/leave-by/RouteMetricsService.h:7-30` is compiled into the shipping lib (`features/leave-by/CMakeLists.txt`) but nothing constructs it; it owns its own speed/overhead defaults (`:16-19`: 4.5 km/h, 25 km/h, 4 min) and its own location sentence and haversine — duplicated in `features/leave-by/RouteMetricsService.cpp` vs `features/leave-by/LeaveByEngine.cpp:137-140` and `client/memories/VoyageStatsService.cpp:31-44`, plus `M_PI` `#define` fallbacks in `RouteMetricsService.cpp:9-11` and `VoyageStatsService.cpp:6-8`.

**Smallest structural fix:** delete `RouteMetricsService` (or wire it and make the engine the single source for the travel sentence); move the haversine into `kit/` once.

### Passes (contrast cases — seams done right)

- `host/pb_hooks/pipeline/enqueue.js` — the derivation engine is **data-driven**: it iterates `descriptors.ENQUEUE`, resolves each subject through `catalog[spec.catalogTable]`, and branches only on descriptor-declared policy (`coalescePolicy`). There is **no `switch` on job kind anywhere in `host/pb_hooks`** (grep: zero matches). `pipeline/contract.js` makes a broken promise a boot failure. `catalog.js` centralizes six tables. This is the OCP model the C++ `AssetChannel` switch regresses from.
- `kit/TimeDomain.h` — one home for ship-time parse/format; `rowFrom` at `host/DayTripRepository.cpp:57-65` is the single HH:MM parse site; `LeaveByEngine` and `AshoreWindow` route formatting through it; `LeaveByNotifier.cpp` deliberately spells no clock.
- `kit/SyncChip.cpp` — one glyph table both channels answer through; `SemanticPalette` is a data-driven `QHash`.
- `app/main.cpp:219-236` — wiring order is correct and `--page` is validated against `DestinationCatalogue` in the one place a page id enters.

---

## Part 2 — Modularity seams

### Missing seams / stringly-coupled registries

1. **`AFTER_WRITE` values are function-name strings.** `host/pb_hooks/catalog.js` centralizes the registry, but its `AFTER_WRITE` entries are strings resolved by `dispatch/after_write.js`; rule/check bodies live in their own libs. A rename breaks the catalog silently — no symbol link across the seam. The seam exists; the coupling through it is by name.
2. **Pack version literals drift.** `ACTIVE_PACKING_ENGINE_VERSION = "2026.08.1"` (`host/pb_hooks/packing_helpers.js:15`), `ACTIVE_ARTWORK_PACK_VERSION` (`artwork_prompt_lib.js:14`), `ACTIVE_CASH_PACK_VERSION` (`cash_planner_lib.js:13`), `ACTIVE_CAPTION_PACK_VERSION` (`caption_lib.js:10`) — four copies of the same literal, plus a fifth differing one `ACTIVE_PACK_VERSION = "2026.09.1"` (`entry_rules_lib.js:17`). Only `packing_climate.js:9` does it right: `climateTwin.pack_version`. The twinned-pack under `kit/data/*/packs/` should be the single owner each lib reads from.
3. **`DETAIL_LIMIT = 1000` defined three times** — `host/pb_hooks/entry_rules_lib.js:20`, `cash_planner_lib.js:16`, `packing_lib.js:13`, each annotated "gap S18". One number, three homes; the server lib that owns prompt truncation should own it once.
4. **`LEGAL_TRANSITIONS` and `PROVENANCE_FIELDS` have already drifted between twins.** `caption_lib.js:20-26` allows `review → requested`, `approved → superseded`, `published → superseded`; `artwork_prompt_lib.js:42-48` allows none of those. Two state machines, copied, already diverging. `PROVENANCE_FIELDS` exists in five places: `caption_lib.js:28-37`, `artwork_prompt_lib.js:79-88`, `walk_lib.js:21`, and `pipeline/descriptors.js:91-100, 179-188, 289-298`. A new provenance field must be added five times. These belong in one shared lib (a `provenance_lib.js`/field catalog) consumed by all lifecycle and descriptor code.
5. **`seasonFromDate` and `subjectFacts` are byte-identical duplicates** — `caption_lib.js:122-132`/`:74-84` vs `artwork_prompt_lib.js:216-224`/`:100-110`. Same season bucketing and same subject-facts projection, written twice (the `hash_lib` comment at `caption_lib.js:47-49` shows the tree already knows how to share).
6. **`asId` is defined in nine files** — `task_cutover_lib.js:13`, `packing_helpers.js:45`, `reminders_eval_lib.js:14`, `timeline_lib.js:45`, `reminders_lib.js:99`, `pipeline/resolve.js:16`, `likeness_lib.js:26`, `after_write_lib.js:15`, `scope_lib.js:87` — and aliased in `entry_rules_lib.js:13`, `cash_planner_lib.js:17`. `asIdList` has four definitions (`scope_lib.js:35`, `after_write_lib.js:22`, `likeness_lib.js:33`, `reminders_util.js:112`). The PocketBase id-normalization helper should live in one shared module.

### Bolted-in numbers (verified, with site and owner)

| Finding | Site | Note |
|---|---|---|
| `DETAIL_LIMIT = 1000` ×3 | `entry_rules_lib.js:20`, `cash_planner_lib.js:16`, `packing_lib.js:13` | One owner: the prompt-truncation lib. |
| Pack version literal ×5 | `packing_helpers.js:15`, `artwork_prompt_lib.js:14`, `cash_planner_lib.js:13`, `caption_lib.js:10`, `entry_rules_lib.js:17` | One owner: the twinned packs under `kit/data/*/packs/` (pattern already proven by `packing_climate.js:9`). |
| Caption word/char defaults ×4 in one file | `caption_lib.js:493-496`, `:598`, `:601`, `:750-752` | One owner: the caption voice pack. |
| LLM `max_tokens: 24`, `stop: ["\n"]`, `temperature: 0.7`, `timeout_ms: 15000` | `caption_lib.js:784-789, 806` | Inline call params — belong in the pack or a params lib. |
| Uniqueness weights `wj > 0.34`, `cj > 0.55` | `caption_lib.js:620-621` | Bare literals. |
| Loop guard `< 200` | `packing_stages.js:348` | Magic cap. |
| Weather thresholds `tHighMax >= 24` ×2 | `packing_stages.js:153, 182` | Data, not code. |
| Capture clip cap `180` / `180000`, tick 50ms, save-ticks `< 300` | `client/capture/QtMediaSource.cpp:276,333-334`; `CaptureSession.cpp:103,400-401,525,542,672` | Media constants — one owner: the capture media module. |
| Caption limit 500, trash retention 7 days | `client/capture/CaptureIndex.cpp:661, 735` | Index-owned; fine, but should be named constants. |
| Face scores `0.6f`, IoU `0.3f`, `320x320`, `112x112`, `128` embedding | `client/faces/OnnxFaceBackend.cpp:94,123,234-235,300,311,318` | Named-ish; verify they are not re-tuned per model. |
| EXIF/MP4 parser guards `256`, `64`, `32`, `±14h`, `2082844800`, `60s`, `15-min` | `client/capture/MediaInstant.cpp:28,73,115,52,292-294,355,313` | Format-parser constants; one owner: the media-instant parser. |
| Walk/taxi defaults 4.5/25/4 min | `features/leave-by/RouteMetricsService.h:16-19` | Dead class — see finding 7. |

### Copied logic (verified pairs)

1. The 11 singleton `create()` bodies + 8 `CreateAttach` globals (finding 3) — the largest literal copy in the client.
2. `seasonFromDate` and `subjectFacts` twins (seam 5 above).
3. `asId` ×9 definitions + 2 aliases, `asIdList` ×4 (seam 6).
4. `newId()` UUID copy: `client/capture/CaptureIndex.cpp:28-31` vs `client/faces/FaceIndex.cpp:22-25`, plus inline copies at `CaptureSession.cpp:365,412`, `CaptureSources.h:186`, `ClockAnchor.cpp:114`, `MediaImport.cpp:184,225`, `PlatformServices.cpp:116`.
5. `extFor`/`mimeFor` kind→extension mapping: `CaptureIndex.cpp:305` vs `CaptureSession.cpp:30`, with `mimeFor` again at `FolderLibraryScanner.cpp:34` and `MediaImport.cpp:12,39`.
6. Windows-mode predicate `apiLevel() == 0 || mediaStoreVersion().isEmpty()` ×3 in `LibraryScanner.cpp:49,221-222,406`.
7. 64px/JPEG-70 thumbnail replica ×4: `FolderLibraryScanner.cpp:19-20,30`, `EyeState.cpp:51,93`, `AndroidLibraryScanner.cpp:30,55`.
8. Haversine + `M_PI` fallback: `RouteMetricsService.cpp:9-11,43-49` vs `VoyageStatsService.cpp:6-8,31-44` (finding 7).

### God files (measured, with verdicts)

| File | Lines | Verdict |
|---|---|---|
| `host/AssetChannel.cpp` | 2196 | **Blocker** — finding 1. |
| `client/memories/MemoriesViewModel.cpp` | 948 | **Blocker** — finding 2. |
| `host/pb_hooks/caption_lib.js` | 929 | Pass (small pure helpers: `slugPart :67`, `seasonFromDate :122`, `placeTokens :170`) — but move the field/state tables out (seams 4-5). |
| `client/capture/CaptureIndex.cpp` | 903 | Pass (one index of captures). |
| `features/today/TodayViewModel.cpp` | 832 | Acceptable — screen-scoped, but owns two channels' wiring + poll timer a `TodayArtworkController` could hold. |
| `features/leave-by/LeaveByViewModel.cpp` | 799 | Acceptable (same shape as Today). |
| `client/capture/QtMediaSource.cpp` | 793 | Acceptable — media probe + encode + EXIF writer, one domain; consider splitting the byte-level JPEG EXIF writer out. |
| `host/pb_hooks/entry_rules_lib.js` | 760 | Pass (table-driven rules); `buildEntryPrompts` at `:575-737` is a 162-line multi-concern function worth splitting. |
| `host/pb_hooks/packing_stages.js` | 689 | Pass (stage data/logic per Brief 07). |
| `client/capture/CaptureSession.cpp` | 694 | Pass. |
| `host/pb_hooks/cash_planner_lib.js` | 643 | Pass; `buildCashPlans` at `:217-343` mixes country set, lines, totals, allocation, merge. |
| `host/pb_hooks/routes_lib.js` | 618 | Pass (route registration). |
| `host/pb_hooks/scope_lib.js` | 588 | Pass (access kernel). |
| `client/PackViewModel.cpp` | 479 | Pass. |
| `client/capture/DayShortlist.cpp` | 471 | Pass (internal rung DSL). |
| `client/screening/ScreeningViewModel.cpp` | 425 | Pass. |

### Seam ownership summary — what should own what, and what becomes unrepresentable after the cut

- **A `DomainChannel` per descriptor** would make a cross-domain reset (the current `resetPipeline`) **unrepresentable**: each domain resets only its own members. Adding an asset type then touches one descriptor + one `DomainChannel`, not the switch at `AssetChannel.cpp:1248-1264`.
- **A shared `provenance_lib.js`** owning transitions + provenance fields makes the two lifecycle rule sets a single table; the caption/artwork drift (seams 4) becomes **unrepresentable** — there is one place to edit.
- **One `asId`/`asIdList` module** makes a differently-behaving ninth copy impossible.
- **The twinned packs under `kit/data/*/packs/`** as owners of version + DETAIL_LIMIT + caption word budgets make the four/five literal copies impossible; a pack bump is the only edit.
- **A `kit/` haversine + `SyncState`/`ChannelState` enum** makes the two conversion tables (`DayTripRepository.cpp:71-82`, `SyncChip.cpp:37-44`) and the two glyph-parsing QML sites redundant — the enum replaces the parse.
- **`ISessionAttachable`** makes adding a screen a two-file change and removes the ordering contract currently held by nothing (`main.cpp:200-206` must run before QML builds each singleton).

---

## Priority order (ranked)

1. **AssetChannel** per-domain channel split — blocker; also converts the kind `switch` (`AssetChannel.cpp:1248-1264`) and the 17-member `resetPipeline` (`:1159-1182`) into per-domain ownership.
2. **MemoriesViewModel** overlay + prompts extraction; delete `g_productionScreening` via the attach seam — blocker.
3. Shared **`provenance_lib.js`** (transitions + provenance fields + `asId`/`asIdList`) — high; the caption/artwork transition drift is already a live divergence.
4. `qmlSingleton<T>()` / `qmlFreshInstance<T>()` replacing the 11 copies; `ISessionAttachable` replacing the seven overloads — high.
5. Move pack version literals + `DETAIL_LIMIT` + caption budgets onto the twinned packs; delete `RouteMetricsService` — medium.
6. `ChannelState` enum + typed `syncFault` property; single check-in verb table; `OccasionFilterService` data table — medium.
7. Client format/media constant naming (CaptureIndex 500/7-day, MediaInstant parser guards) — low.
