# Design: Brief 09 — Hero Caption Pipeline

| Field | Value |
|---|---|
| **Document** | Design for Build Brief 09 — hero caption pipeline |
| **Project** | TripPlanner — Android + Windows (Qt/QML/C++), PocketBase, offline-first |
| **Author** | TripPlanner design (for Kelby) |
| **Date** | 2026-08-14 |
| **Status** | Shipped. Work order never existed; this brief is the contract. |
| **Depends on** | Briefs 01–05 and 07–08 in tree. Brief 06 fixture client. Brief 06b artwork channel (image path only). |
| **Immediate use** | The handwritten sentence under the Today polaroid (`Today.postcardCaption`). |
| **Generation host** | dad2023. SERVER-2019 never runs the writer. The Qt client never calls a model. |
| **Numbering** | This brief is **09**. Cross-brief references use the full form, for example **Brief 08 K9** or **Brief 06b K6**. |

> **File attribution changed on 2026-08-22. Every K constraint below still holds.**
> The three enqueue files this brief named — `days_caption_lib.js`, `days_caption.pb.js`,
> `occasions_caption.pb.js` — are **deleted**. Caption enqueue now runs on the shared derivation
> engine in `host/pb_hooks/pipeline/`, driven by `CAPTION_DESCRIPTOR` and the `CAPTION_OF` catalog
> rows, through one wired half, `host/pb_hooks/derive.pb.js`. The artwork files this brief points at
> for shape (`days_artwork_lib.js`, `days_artwork.pb.js`) are deleted for the same reason.
> Read every filename below as the behaviour it names, not as a file that exists. The behaviours
> map: skip-if-live vs restamp-and-supersede is `coalescePolicy`; pending-only (K25) is
> `liveStatuses` / `lastGoodStatuses`; the day-keyed vs stop-keyed split (K5/K9) is still two
> separate catalog tables; the trip-wide snapshot (K23) is `contextShape: "envelope"` plus
> `CAPTION_OF.days.sources`; an occasion dirtying its parent day (K27) is
> `CAPTION_OF.days.dirtySignals`. See `docs/tdd-01-architecture.md` §6.3 and invariant I3.

This document locks the hero caption pipeline. K table and PR Plan are the contract.

**Key Decision numbering:** all **K1–K27** below are **Brief 09** decisions.

---

## Overview

The Today polaroid already has a picture path (Brief 08 / 06b). The sentence under that picture does not. `Today.postcardCaption` is a pass-through of `postcardNote` from `D:\projects\tripplanner\client\fixtures\escape_day6.json`. Six of the 17 Escape days share "a day at sea". Several port notes start with the place the stamp already names. Punctuation is missing. Kelby has ruled that coding agents must not author this copy.

This brief builds a pipeline that mirrors artwork for **text**: a request row, a hook that stamps facts and a seed, a local writer on dad2023, a uniqueness gate, a deterministic punctuation pass, an approve step, and an export the fixture client can read. The writer is a small local LLM. It is not ComfyUI and not a cloud token. The Qt client stays fixture-only in this slice.

---

## Background and motivation

### Current state

| Piece | State |
|---|---|
| Polaroid picture | Brief 08 / 06b. Request → `artworks` → dad2023 ComfyUI → `file://` or QRC bundle. |
| Polaroid caption | `TodayViewModel::postcardCaption()` at `D:\projects\tripplanner\features\today\TodayViewModel.cpp:354` returns `m_fixture->data().postcardNote`. No pipeline. |
| QML paint | `D:\projects\tripplanner\features\today\qml\JournalPhoto.qml:42–52`. One `Text` on the polaroid foot. Dancing Script, 20 px, `Skin.muted`. `elide: Text.ElideRight`. **No wrap.** |
| Fixture notes | `D:\projects\tripplanner\client\fixtures\escape_day6.json`. 17 `postcardNote` values. **Six** sea days say "a day at sea" (27 Sep; 30 Sep–3 Oct; 5 Oct). Port notes often start with the place ("ashore in Madeira"). None use sentence case or a terminal period. |
| Stamp | `Today.stampPlace` / `stampRegion` already name the place in uppercase. A caption that repeats the place wastes the only line. |
| Word budget | `Today.postcardCaption` is in the CHROME allow list in `D:\projects\tripplanner\client\tools\word_budget_check.py:41`. `tst_hero_chrome.cpp:58` pins the Halifax-day Today total at **26 words**, of which the current note is 5. |
| Memories caption | `memories.caption` in `D:\projects\tripplanner\host\pb_migrations\002_collections.js:274`. User capture. T4. Not this pipeline. |
| Artwork facts | `ARTWORK_OF.days` in `D:\projects\tripplanner\host\pb_hooks\catalog.js:18` reads `port_name`, `country`, `kind`, `date`. Subject key is `country` + `port_name`. **One image per stop.** |
| Day schema | `days` has `date`, `kind`, `port_name`, `country`, `currency`, `ship_time_offset_min`. No weather field. Climate bands already exist per date in `D:\projects\tripplanner\kit\data\packing_climate\packs\2026.08.1.json`. |
| K9 | No words inside a generated image. Captions are QML text. |

### Why the image pipeline cannot carry this

Artwork keys a stop as `country` + `port_name`. Two Halifax days share one postcard. The artwork day hook **does** enqueue sea days (`D:\projects\tripplanner\host\tests\artwork\days_request.test.js:97–117`): empty-country rows become `days:/atlantic` and `days:/atlantic-crossing`. Four crossing days share that second key, so a second request is skipped. If captions used the same key they would collapse those four days to one sentence. The product needs **17 distinct sentences**. The writer is also a different machine: a language model, not a diffusion graph. `artworks` carries `image`, `width`, `height`, `image_sha256`, and a ComfyUI worker. Putting text jobs in that table mixes two providers, two subject keys, and two uniqueness domains.

### Pain this brief closes

1. Agents author fixture copy. Kelby has forbidden that.
2. Sea days collide. The itinerary has six sea days and one shared note.
3. Captions repeat the stamp. The place is already on the photograph.
4. Punctuation is wrong. That part is format, not authorship.
5. There is no provenance. Nobody can regenerate a caption from a record.

### What this is not

`docs\product-spec.md` §10.5 is a drafted **journal entry** for the whole day. `docs\app-spec.md` § captions.txt is a **book-pack export**. Both may later read the same approved sentence. Neither is this slice. This slice writes the one line under the polaroid.

---

## Goals and non-goals

### Goals

1. **An automated writer.** A tool or worker produces every hero caption. No agent types the sentence.
2. **One caption per day, refreshed when that day's events change.** Seventeen Escape days produce seventeen subject keys. A later add, edit, or delete of an occasion on that date dirties the caption. Sea days do not share a key.
3. **Engineered uniqueness.** A trip-level ledger rejects a near-duplicate and retries with a new seed.
4. **A local, auditable provider.** The writer runs on dad2023. No cloud token.
5. **A voice pack.** Curated, twinned, gated. The model does not invent the house voice.
6. **Deterministic punctuation.** Sentence case and a terminal period are a post-process. They are not generated content.
7. **No place-name opener.** The caption must not start with the stamp place or country.
8. **A hard length cap** that fits the polaroid foot and the chrome word budget.
9. **Full provenance** on every approved row, in the Brief 08 spirit.
10. **Fixture-honest delivery in this slice.** Export writes a captions bundle. The client does not open `:8091` for text.
11. **Gate coverage.** Every seam gets expected, edge, and error cases. 99% line / 95% branch on the server side.

### Non-goals

- Words painted into the postcard image (**Brief 08 K9**).
- ComfyUI as the caption writer.
- A cloud LLM.
- A change to `memories.caption`.
- A Qt Network caption channel (that is a later brief, in the 06b shape). Brief 06b already links `Qt6::Network` under `D:\projects\tripplanner\host\`. This slice adds no Network outside that exception, and no `:8091` in QML.
- Occasion-card captions (a different surface). Occasion **titles** are hero-caption facts (**K23**). The whole detail sheet is not.
- The §10.5 drafted journal entry.
- The book-pack `captions.txt`.
- Daily weather fields on `days`.
- Generation on the phone or on SERVER-2019.
- Push text that contains a caption.
- Agents filling `postcardNote` by hand.

---

## Key Decisions

| # | Decision | Rationale |
|---|---|---|
| **K1** | **Do not outsource the writer to a cloud LLM.** The writer is `llama3.2:3b` on CPU via Ollama on dad2023 (**Q1**). | Images already generate on dad2023. Cloud tokens for images were declined. Caption facts must not leave the tailnet. A local call is auditable and has no invoice. A 3B-class model on CPU leaves the RTX 4070 free for ComfyUI. |
| **K2** | **Do not use ComfyUI to write or paint the caption.** No diffusion text. No OCR of painted words. | **Brief 08 K9.** Painted text is unreliable and it bypasses the word-budget and contrast gates. The polaroid foot is QML `Text`. |
| **K3** | **ComfyUI vision / CLIP / BLIP is not a v1 input.** The writer does not look at the postcard. | The traveler already sees the picture. A describe-this-image pass restates the landmark and tends to open with the place name — the exact fault we must kill. It also couples caption jobs to image jobs, so a sea day with only a plate cannot get a caption. Distinctive facts come from the itinerary and a curated facts pack, not from pixels. |
| **K4** | **Hybrid writer: facts + voice pack + local model + uniqueness gate + punctuation post-process.** Facts include the day's occasion titles, not only port/kind/climate/token. Not pure templates. Not a free chat call. | Pure templates collide on six sea days. A free chat call drifts and duplicates. Event edits must change the sentence (**K23**). The pack locks voice and bans. The model fills one short sentence. The gate enforces uniqueness. Punctuation is code. |
| **K5** | **New sibling collection `captions`. Do not add a `caption` role to `artworks`.** | Artwork is one image per stop. A caption is one sentence per day. The image worker talks to ComfyUI and writes a file. The caption worker talks to Ollama and writes text. A shared table would overload `ARTWORK_OF`, the live unique index, and the provider interface. See Alternatives. |
| **K6** | **Subject key is the day date, not `country` + `port_name`.** `CAPTION_OF.days.subjectKey = ["date"]`. Role is `hero`. Example: `days:2026-09-30`. **`trip` is required.** The live unique index is `(trip, subject_key, role)`. | Four Atlantic-crossing days share artwork key `days:/atlantic-crossing`. They must not share a caption key. Date is unique per trip calendar, not across trips. The hook stamps `trip` from the day. `days.trip` is required (`D:\projects\tripplanner\host\pb_migrations\002_collections.js:67`). If PocketBase 0.39 rejects a relation column in the unique index, add required text `trip_id` (the day trip id) and index `(trip_id, subject_key, role)` instead. |
| **K7** | **`captions` uses template T1** through `define()` in `D:\projects\tripplanner\host\pb_hooks\collection_rules.js`. Superuser is break-glass for seed, not a second access model. | Same as `artworks`. Members read. Editors write. |
| **K8** | **`captions` is not in `PARENT_OF`.** The client (or request tool) supplies `scope`. `AFTER_WRITE` check `assertCaptionSubjectScope` requires equal scope with the day. | Same non-parent path as **Brief 08 K4** / outfits. |
| **K9** | **A new catalog table `CAPTION_OF`** in `D:\projects\tripplanner\host\pb_hooks\catalog.js`. Do not reuse `ARTWORK_OF` and do not add `captions` to `PARENT_OF`. | A new subject type is a table entry. Caption facts, key, and voice are not artwork style. |
| **K10** | **Voice and day facts live in twinned packs**, gated like artwork styles. | Source of truth under `D:\projects\tripplanner\kit\data\caption_voice\packs\` and `D:\projects\tripplanner\kit\data\caption_facts\packs\`. JS twins under `host/pb_hooks/`. `host/tools/sync-caption-voice.mjs` and `host/tools/sync-caption-facts.mjs` fail the server gate on drift. |
| **K11** | **Uniqueness is a reject/retry loop**, not a hope. Ledger is other rows on the same `trip` with non-empty `text` and a **different** `subject_key`. Skip empty `text`. Exclude `superseded` / `rejected` / `failed`. Word 3-gram Jaccard > 0.34 or char 4-gram Jaccard > 0.55 fails. Jaccard is 0 when either side has fewer than `n` grams. Also reject a shared opening bigram, a place-name opener, a banned stem, and a length miss. **`uniqueness_score` is the max of the two Jaccards** against the worst peer. Max **5 uniqueness** attempts (each persists `attempt` + `seed` on the generating row). Max **3 provider** failures (`provider_fails`, same seed). Then `failed`. | 17 short sentences will collide without a ledger. A `--retry` of Halifax must not be compared to the published Halifax line. A crash must not lose the attempt count. Provider timeouts must not burn uniqueness seeds. |
| **K12** | **Punctuation is a pure post-process** in `caption_lib.js`. The stored `text` is display-ready. The ViewModel does not re-punctuate. | QML computes nothing (**Brief 06 K7**). Sentence case + terminal `.` is format, not authorship. Doing it at write time keeps the bundle and the screen identical. |
| **K13** | **Hard cap: 4–6 words and 28 characters**, including the period. Target 4–6 words and 18–27 characters. One sentence. No wrap. | Polaroid foot is one line, ~296 px. Eight English words almost never fit 28 characters (eight 3-letter words + spaces + period = 32). Six words of length 3 plus five spaces plus a period is 24 and fits. Punctuated Halifax is 5 words and 27 characters. Elide stays a defect, proven by a look-lock crop of the longest approved line (PR 7). |
| **K14** | **Never start with the stamp place, the country, or a prefix stem.** After `normalize`, strip a leading `the` / `a` / `an`, then test the opener. Prefix stems (`a day at`, `a day in`, `ashore in`, `another day`) are start-of-string. Marketing words (`beautiful`, `stunning`, `unforgettable`, `breathtaking`) are whole-word hits **anywhere**. | `The Halifax dawn.` must fail. `New morning light.` must pass (trip-wide splits are not banned). `The stunning rock.` must fail. `A day at sea.` must fail. |
| **K15** | **Worker success that passes every gate writes `approved`.** The first Escape batch is auto-approve (**Q4**). `--hold` remains an optional worker and request flag for later batches; default is off. It is not the first-batch path. `caption-review.mjs` can still reject after the fact. **`--hold` is caption-only.** Artwork `parseWorkerFlags` has no such flag (`D:\projects\tripplanner\host\tools\artwork-worker-lib.mjs:45–61`). Do not copy that parser blindly. | Kelby 2026-08-14: first 17 do not wait on a scan. There is no path that skips the uniqueness gate. |
| **K16** | **PR 1–5 and PR 6 deliver the server pipeline and a look-lock bundle.** `export-caption-bundle.mjs` still writes `D:\projects\tripplanner\client\assets\captions\captions_manifest.json`. `postcardCaption()` prefers last-good live text, then the bundle, then `postcardNote`. **PR 6b** adds a live caption channel that reuses Brief 06b `ArtworkTransport` / `QNetworkArtworkTransport`. No second Network stack. | The fixture client cannot edit events yet. Look-lock still needs a bundle. Event-driven refresh cannot wait for a later brief: server coalesce must exist before the first live editor. |
| **K17** | **Agents must not author `text` or `postcardNote`.** The only writers are the worker and Kelby `--override`. **`--override` is the finished sentence, not a prompt.** A passing override stamps `text` / `text_raw` / `text_hash`, sets `prompt_source = override`, and lands at `approved` (or `review` if the request tool is passed `--hold`). The worker never calls `generate()` on that row. A failing override is a 400. **Do not copy** `D:\projects\tripplanner\host\tools\artwork-request-lib.mjs` override semantics (that flag is an image prompt; the image worker still renders). | Product ruling. Artwork override and caption override are different types. |
| **K18** | **Climate bands are readable facts. No new `days.weather` field.** The caption hook may read the packing climate pack by date (`t_low_c`, `t_high_c`, `precip_likely`, `port_tags`). | Climate already exists and is gated. A new weather column is a live schema change we do not need. Climate is climatology, not a forecast; the voice pack must not claim a live sky. |
| **K19** | **The caption model runs on CPU on dad2023.** It must not take the 4070 from ComfyUI. | 128 GB system RAM. A 3B model is fine on CPU. Image jobs keep VRAM. |
| **K20** | **Notification text stays generic.** A caption never enters a push title or body. | Existing product law. Captions are itinerary colour, not secrets, but push is not a caption surface. |
| **K21** | **Test first.** Every new behavior starts as a failing test. Every seam has expected, edge, and error cases. | `D:\projects\tripplanner\CLAUDE.md`. |
| **K22** | **`postcardCaption` stays a CHROME bind, but the word pin becomes a cap.** `tst_hero_chrome.cpp` counts Today chrome **without** the caption as a fixed number, and asserts `wordCount(postcardCaption())` is in `4..6`. | A generated string of varying length cannot keep the Halifax total of 26. The bind name stays in the allow list so an unknown paint still fails the gate. Min 4 matches the uniqueness floor. Max 6 is the reachable word cap under 28 characters. |
| **K23** | **A hero caption is stale when the canonical day snapshot changes.** Snapshot = date, kind, port_name, country, climate bands, signed facts-pack token, and **ordered occasion ids + titles**. Title is `occasions.label` if non-empty, else `kind`. Order is `start`, then `id`. Hash that snapshot as `facts_hash` (sha256 of `stableStringify`). Store `facts_hash` on the caption row. A write that leaves the hash unchanged is a no-op. **Q6 is overruled.** Occasion titles and ids are writer facts. Do not put `detail`, `dress_code`, `booking_ref`, or activity cost in the snapshot. | Kelby 2026-08-14: add, edit, or delete of the day's events must update the line. The detail sheet is a different surface. |
| **K24** | **The worker re-reads `days` + that day's `occasions` at generate time.** It does not trust a snapshot frozen on the first dirty signal. Before each `generate` call and again before writing `approved`, it rebuilds the snapshot and `facts_hash`. If the hash moved, it restamps prompt/seed and continues `generateLoop` (not a uniqueness miss). Offline edit A then edit B then online → one generate that sees A+B. | A hook that queued on edit A would otherwise miss edit B. |
| **K25** | **At most one pending hero row** (`requested` / `generating` / `review`) per `(trip, subject_key, role)`. A later dirty signal restamps that row's `facts_json`, `facts_hash`, prompt, and seed. It does not enqueue a second job. An `approved` or `published` row with a different `facts_hash` causes a **new** `requested` row with `supersedes` set (same as `--retry`). Last-good `text` stays on the old row. The pending unique index **excludes** `approved` and `published` so last-good and refresh can coexist. No `stale` field. | Artwork skips when any live row exists, including `approved`. Captions cannot: a finished sentence must refresh. (2026-08-22: that comparison was `days_artwork_lib.js`, now deleted. The two behaviours are `coalescePolicy: "skip-if-live"` and `"restamp-and-supersede"` in `pipeline/descriptors.js`, with `liveStatuses` / `lastGoodStatuses` carrying the pending-only rule. `coalesce.decide` raises on any third policy, so neither side can inherit the other's default.) PocketBase 0.39 rejects `WHERE IN`; the index uses `status !=` for terminal **and** `approved` / `published`. |
| **K26** | **Last-good caption stays on screen** until a newer `approved` text arrives. Generate fail, poll timeout, or forever-offline does not blank the polaroid foot. `postcardCaption()` order: channel last-good, then bundle, then `postcardNote`, then empty. | A missing line under the stamp is worse than a slightly old line. |
| **K27** | **Server coalesce is in this brief. Client dirty-queue is not, until the first event-edit surface.** `days_caption.pb.js` and `occasions_caption.pb.js` run after successful writes (same after-success shape as `D:\projects\tripplanner\host\pb_hooks\days_artwork.pb.js`). Occasion delete loads the parent `day` and dirties that day. The Brief 06 client cannot edit events today; hooks still land so the first live editor cannot flood jobs. PR 6b reuses `ArtworkTransport` for a `CaptionChannel` when that editor exists. Offline event edits stay local until sync; one request per dirty day after a successful event sync. **[2026-08-22, attribution only: those three files are deleted. The same after-success shape now runs from `host\pb_hooks\derive.pb.js`, and the occasion-write-dirties-its-day rule is `CAPTION_OF.days.dirtySignals`. Occasion delete is still registered and still dirties the parent day. The constraint is unchanged.]** | Kelby: multiple offline changes → one online generate from the latest day state. |

---

## Proposed design

### High-level architecture

```mermaid
flowchart TB
  subgraph server [SERVER-2019 :8091]
    Days[days]
    Occ[occasions]
    Cap[captions]
    Enq[pipeline/ engine + derive.pb.js]
    Hook[caption.pb.js thin]
    Lib[caption_lib.js pure]
    Voice[caption_voice_pack.js twin]
    Facts[caption_facts_pack.js twin]
    Climate[packing_climate_pack.js]
  end

  subgraph gen [dad2023]
    Worker[caption-worker.mjs]
    Ollama[Ollama CPU llama3.2:3b]
    Gate[uniqueness + punctuate]
  end

  subgraph dev [Kelby box]
    Request[caption-request.mjs]
    Review[caption-review.mjs]
    Export[export-caption-bundle.mjs]
  end

  subgraph phone [Qt client]
    Man[captions_manifest.json]
    Fix[FixtureTrip]
    Ch[CaptionChannel via ArtworkTransport]
    VM[TodayViewModel.postcardCaption]
    QML[JournalPhoto.qml]
  end

  Days --> Enq
  Occ --> Enq
  Enq -->|coalesce pending or retry| Cap
  Hook --> Lib
  Lib --> Voice
  Lib --> Facts
  Lib --> Climate
  Hook --> Cap
  Request --> Cap
  Worker -->|lease, reread snapshot, generate| Cap
  Worker --> Ollama
  Worker --> Gate
  Review --> Cap
  Cap --> Export
  Export --> Man
  Man --> Fix
  Ch -->|poll last-good text| Cap
  Fix --> VM
  Ch --> VM
  VM --> QML
```

PR 1–5 and PR 6 stay fixture-honest for look-lock: the bundle is still a build-time file. PR 6b talks to PocketBase through the existing Brief 06b transport. The worker still re-reads the day on dad2023. QML still computes nothing.

### What a caption subject is

A caption subject is a `days` row. `CAPTION_OF` declares what the writer may read.

```js
// D:\projects\tripplanner\host\pb_hooks\catalog.js  — new export
CAPTION_OF: {
  days: {
    roles: ["hero"],
    facts: ["kind", "date", "port_name", "country", "currency", "ship_time_offset_min"],
    occasionFacts: ["id", "label", "kind", "start"],
    subjectKey: ["date"],
    voice: "journal-note",
  },
}
```

`occasionFacts` is not a `days` column. The hook and the worker load `occasions` where `day` equals the subject id (`PARENT_OF.occasions` is `day` → `days`, `D:\projects\tripplanner\host\pb_hooks\catalog.js:29`). Title for the snapshot and the prompt is `label` if non-empty, else `kind`. `start` is sort only. `002_collections.js:95–121` plus `008_timeline_fields.js` are the live occasion fields. Do not read `activities`.

`AFTER_WRITE` gains `captions: "assertCaptionSubjectScope"`. That name must also land in `AFTER_WRITE_IMPL` in `D:\projects\tripplanner\host\pb_hooks\scope_lib.js`. `resolveAfterWriteCheck` throws `"catalog AFTER_WRITE names unknown check"` if the catalog names a function that is not in the impl map (`D:\projects\tripplanner\host\tests\artwork\catalog.test.js` pins the 1:1 match). The body stays in `after_write_lib.js`. `scope_lib.js` exports a thin wrapper, same as `assertArtworkSubjectScope` at `scope_lib.js:339–344`.

Derived context is resolved by the hook and passed into the pure lib. The lib reads no clock and no database.

**How the hook loads siblings.** On create it loads the subject `days` row, reads `trip` (required), loads `trips.start` (artwork already does this in `artwork.pb.js`), and lists every `days` row with that `trip`. It sorts those rows by `date` (ISO `YYYY-MM-DD`). It passes that frozen list into `deriveContext`. It does not query the clock.

| Context field | Formula | Why it exists |
|---|---|---|
| `day_index` | `captionDayIndex(tripStart, date)` in `caption_lib.js`: `Math.round((b - a) / 86400000) + 1` on the UTC midnight of each ISO date. 0 if either parse fails. | Distinguishes the 17 days. Same arithmetic as the private `dayNumber` in `artwork_prompt_lib.js:271–277`. **Copy the three lines. Do not import or export that helper.** It is not on `module.exports` (exports start at line 513). PR 1 must not depend on `artwork_prompt_lib.js` or `catalog.js`. |
| `days_in_trip` | `siblingDays.length` (count of `days` rows, not the calendar span) | Prompt "day N of M" |
| `slot` | `slotOf(kind)` | Slot recipes in the voice pack |
| `sea_run_index` | 1-based index inside the current sea run | Day 2 of a crossing is not day 1 |
| `sea_run_length` | Length of that run | "first night" vs "still mid-ocean" vs "land tomorrow" |
| `sea_name` | `port_name` when `kind === "sea"` (may be `Atlantic`, `Atlantic crossing`, or empty) | Names the water. Also a place token. |
| `climate` | `climateWords(pack.by_date[date])` — at most two words, never a °C dump | Cool / wet / warm |
| `distinctive` | `deriveDistinctive(...)` from the day's occasions, slot, sea-run, and climate. Not a facts-pack paste. Empty only when those inputs are empty. | One sensory or activity fact the model may use. Same-kind days still differ via sea-run or occasion titles. |
| `occasions` | `{ id, title, start }[]` sorted by `start` then `id` | Writer facts for today's events. Max four titles in the prompt. |
| `facts_hash` | sha256 of `canonicalSnapshot(...)` | Invalidation key. **K23**. |
| `place_tokens` | `placeTokens(day, siblingDays)` — see K14 | Ban list for the opener check and the facts-pack gate |
| `season` | date month, same helper as artwork | Shared language with the postcard |

**Canonical snapshot** (pure, in `caption_lib.js`). `facts_hash = sha256Hex(stableStringify(snapshot))`. Key order is fixed by `stableStringify`.

```js
{
  date: "2026-09-28",
  kind: "port",
  port_name: "Halifax",
  country: "Canada",
  climate: { t_low_c: 8, t_high_c: 15, precip_likely: true, port_tags: [] },
  signed_token: "",
  occasions: [
    { id: "occ1", title: "Old Town walk", start: "10:00" },
    { id: "occ2", title: "dinner", start: "18:30" }
  ]
}
```

`loadDaySnapshot(app, dayId)` (hook/worker only) reads the day, lists occasions for that day, maps titles, sorts, attaches climate, then calls `canonicalSnapshot` + `factsHash`. Distinctive is derived in `deriveContext`. The lib does not query PocketBase.

If `facts_hash` on the live pending or last-good row equals the new hash, enqueue is a no-op.

**Sea run.** After the date sort, a run is a maximal consecutive slice where every row has `kind === "sea"`. Index is 1-based. Calendar gaps do not matter; `expandCalendar` already fills Escape. 27 Sep is a run of 1. 30 Sep–3 Oct is a run of 4. 5 Oct is a run of 1.

**`slotOf(kind)`.** `embark`, `sea`, `port`, `disembark` map to themselves. `drive`, `rest`, and any other `days.kind` (`002_collections.js:74`) map to `port`. Unknown kinds are not a create error. A rest day still wants a caption.

**`placeTokens(day, siblingDays)`.** Build a unique list, lower-cased, accents stripped with the same NFD + strip combining-marks path as `slugPart` in `D:\projects\tripplanner\host\pb_hooks\artwork_prompt_lib.js:150–156`:

1. Full `port_name`, full `country`, and `sea_name` of **this** day.
2. Whitespace or comma splits of **this day's** strings only. Drop a split shorter than 4 letters (`de`, `NS`, `UK`, `New`). Keep `York`, `Sydney`, `Halifax`, `Atlantic`, `crossing`.
3. Full `port_name` and full `country` of every sibling day. **No splits** on sibling names. `New York` is banned as an opener on every day. `New` is not.

On a Halifax day, `The Halifax dawn.` fails (this-day full name). On any day, `New morning light.` passes (trip-wide list has `New York`, not `New`). On a crossing day, `Crossing swell.` fails (this-day split of `Atlantic crossing`, 8 letters). Pin both the pass and the fail in Seam 3.

The `facts` list is an allow list and a privacy control. A booking reference, a traveler name, or a document number cannot reach the model.

### Why per-day, with numbers

Escape days from `D:\projects\tripplanner\host\tests\fixtures\reference-trip-data.js` `DAY_DEFS`:

| Day | Date | Kind | Port | Artwork key (stop) | Caption key (day) | Current note |
|---|---|---|---|---|---|---|
| 1 | 2026-09-26 | embark | New York | `days:usa/new-york` | `days:2026-09-26` | the afternoon we boarded |
| 2 | 2026-09-27 | sea | Atlantic | `days:/atlantic` (still requested) | `days:2026-09-27` | a day at sea |
| 3 | 2026-09-28 | port | Halifax | `days:canada/halifax` | `days:2026-09-28` | the morning we went ashore |
| 4 | 2026-09-29 | port | Sydney NS | `days:canada/sydney-ns` | `days:2026-09-29` | a day in Sydney |
| 5–8 | 2026-09-30 … 10-03 | sea | Atlantic crossing | `days:/atlantic-crossing` (one key, four days) | four keys | a day at sea × 4 |
| 9 | 2026-10-04 | port | Ponta Delgada | `days:portugal/ponta-delgada` | `days:2026-10-04` | ashore in the Azores |
| 10 | 2026-10-05 | sea | (empty) | `days:/` (still requested) | `days:2026-10-05` | a day at sea |
| 11 | 2026-10-06 | port | Madeira | `days:portugal/madeira` | `days:2026-10-06` | ashore in Madeira |
| 12 | 2026-10-07 | port | Gibraltar | `days:uk-territory/gibraltar` | `days:2026-10-07` | ashore in Gibraltar |
| 13–16 | 2026-10-08 … 10-11 | port | Motril / Melilla / Ibiza / Palma | four keys | four keys | ashore in *place* |
| 17 | 2026-10-12 | disembark | Barcelona | `days:spain/barcelona` | `days:2026-10-12` | the morning we left |

Artwork still enqueues those sea days. Days 5–8 share one live artwork row. Day 2 and day 10 get their own stop keys. Captions must not share any of those keys. Six sea days, six `"a day at sea"` notes.

### Voice pack

Source: `D:\projects\tripplanner\kit\data\caption_voice\packs\2026.08.1.json`  
Twin: `D:\projects\tripplanner\host\pb_hooks\caption_voice_pack.js`  
Gate: `D:\projects\tripplanner\host\tools\sync-caption-voice.mjs`

```json
{
  "pack_version": "2026.08.1",
  "prompt_version": 1,
  "voice": {
    "journal-note": {
      "speaker": "a woman writing one line in a travel journal",
      "register": "plain, warm, specific, not marketing",
      "form": "one sentence, 4 to 6 words, no clause pile",
      "address": "we / the day / the water / the town. Never you. Never the reader."
    }
  },
  "slots": {
    "embark": "the feeling of leaving, not the terminal name",
    "sea": "water, weather band, crossing progress, or ship-board quiet. Distinguish this night from the last.",
    "port": "one sensory or activity fact. Not the place name. Not 'ashore in'.",
    "disembark": "leaving the ship, not the city name"
  },
  "banned_prefix_stems": [
    "a day at",
    "a day in",
    "ashore in",
    "another day"
  ],
  "banned_anywhere_words": [
    "beautiful",
    "stunning",
    "unforgettable",
    "breathtaking"
  ],
  "max_words": 6,
  "min_words": 4,
  "max_chars": 28,
  "target_words": [4, 6],
  "providers": {
    "ollama-local": {
      "model_id": "llama3.2:3b",
      "license": "Llama 3.2 Community",
      "device": "cpu"
    }
  }
}
```

`prompt_version` moves when the writer-prompt template changes. `pack_version` moves when any voice content changes. Both land on every row.

The locked default model is **`llama3.2:3b` on CPU** (**Q1**). `model_id` in the pack records that. A later pack edit can change the string; the schema does not.

### Facts pack

Source: `D:\projects\tripplanner\kit\data\caption_facts\packs\2026.08.1.json`  
Twin: `D:\projects\tripplanner\host\pb_hooks\caption_facts_pack.js`  
Gate: `D:\projects\tripplanner\host\tools\sync-caption-facts.mjs`

This pack is leftover shape from PR 1 (date → slot, empty unsigned tokens). It is **not** writer fuel. Distinctive facts come from `deriveDistinctive` on the day's occasions, slot, sea-run, and climate. Do not paste tokens here. Do not mark `signed: true`.

**PR 1 shipped the shape and the gate.** Every date stays `signed: false` with an empty `token`. The worker ignores pack tokens.

```json
{
  "pack_version": "2026.08.1",
  "trip": "escape-2026",
  "by_date": {
    "2026-09-26": { "token": "", "slot": "embark", "signed": false },
    "2026-09-27": { "token": "", "slot": "sea", "signed": false },
    "2026-09-28": { "token": "", "slot": "port", "signed": false },
    "2026-09-29": { "token": "", "slot": "port", "signed": false },
    "2026-09-30": { "token": "", "slot": "sea", "signed": false },
    "2026-10-01": { "token": "", "slot": "sea", "signed": false },
    "2026-10-02": { "token": "", "slot": "sea", "signed": false },
    "2026-10-03": { "token": "", "slot": "sea", "signed": false },
    "2026-10-04": { "token": "", "slot": "port", "signed": false },
    "2026-10-05": { "token": "", "slot": "sea", "signed": false },
    "2026-10-06": { "token": "", "slot": "port", "signed": false },
    "2026-10-07": { "token": "", "slot": "port", "signed": false },
    "2026-10-08": { "token": "", "slot": "port", "signed": false },
    "2026-10-09": { "token": "", "slot": "port", "signed": false },
    "2026-10-10": { "token": "", "slot": "port", "signed": false },
    "2026-10-11": { "token": "", "slot": "port", "signed": false },
    "2026-10-12": { "token": "", "slot": "disembark", "signed": false }
  }
}
```

The twin gate fails a date that is missing, a `signed: true` row with an empty token, a token over 4 words, a token that starts with a prefix stem, a token that contains a marketing anywhere-word, or a token whose words intersect `placeTokens` for that date or for the trip. `leaving Canada astern` cannot be signed (`Canada` is a trip-wide full country). `last Spanish quay` **can** be signed: `Spanish` is not `Spain`, and this gate is an exact-word intersect, not a stemmer. Do not add an adjective map. Those checks remain so a leftover signed row cannot sneak in. Nobody pastes tokens (**Q9 overruled**). A token that is itself a caption is a pack defect.

Do not invent `cliff levadas` (or any other token) and mark it signed.

Climate words are derived in `climateWords(band)`. Fixed order. Cap two. Never emit a digit or `°`:

1. If `precip_likely`, push `wet`.
2. Then one temp word from `t_high_c`: ≤ 12 → `cold`; ≤ 15 → `cool`; ≤ 22 → `mild`; else `warm`.
3. If the list still has room and `port_tags` contains `water`, push `harbour`.
4. Return `list.slice(0, 2)`.

Halifax (`t_high_c` 15, `precip_likely` true) → `["wet", "cool"]`. Pin that.

### Pure caption library

`D:\projects\tripplanner\host\pb_hooks\caption_lib.js`. Pure. Requires the voice pack, the facts pack, and the climate pack. **PR 1 does not import `catalog.js`.** Every function that needs `CAPTION_OF` takes `spec` as an argument. PR 2's hook loads `CAPTION_OF` and injects it. No database, no clock, no network, no randomness.

| Export | Input | Output |
|---|---|---|
| `subjectFacts(collection, row, spec)` | names, row, spec | ordered `{ name, value }[]` — only allow-listed fields |
| `subjectKey(collection, row, spec)` | as above | `days:2026-09-30` |
| `slotOf(kind)` | day kind | `embark` / `sea` / `port` / `disembark`; `drive` / `rest` / other → `port` |
| `placeTokens(day, siblingDays)` | this day + trip days | unique accent-stripped token list |
| `climateWords(band)` | one climate row | at most two words, never `°` or a digit |
| `captionDayIndex(tripStart, date)` | two ISO dates | 1-based day number, or 0. Copied formula, not an artwork import |
| `deriveContext({ row, tripStart, siblingDays, climate, factsPack })` | frozen inputs | context object above |
| `buildWriterPrompt(facts, context, voice, ledger)` | stamped inputs | `{ prompt, stop, max_tokens }` |
| `seedFor(subjectKey, role, promptHash, attempt)` | strings, int | uint32 — same helper shape as artwork |
| `punctuate(raw)` | model string | `{ ok, text }` |
| `normalize(text)` | string | lower, no punct, accents stripped, collapsed space |
| `wordNgrams(text, n)` | string, n=3 | `Set` (empty if fewer than `n` words) |
| `charNgrams(text, n)` | string, n=4 | `Set` (empty if fewer than `n` chars) |
| `jaccard(a, b)` | two sets | 0..1; **0 if either set is empty** |
| `placeOpener(text, placeTokens)` | sentence, tokens | boolean — strip leading article first |
| `bannedStem(text, voice)` | sentence, pack | boolean — prefix stems vs anywhere-words |
| `lengthOk(text, voice)` | sentence, pack | boolean — 4..6 words and ≤ 28 chars |
| `uniquenessCheck(text, ledger, spec, selfKey)` | candidate + other live texts | `{ ok, reasons[], uniqueness_score }` |
| `nextStatusAllowed(from, to)` | two statuses | boolean — same table as artwork, including `generating → approved` |
| `provenanceComplete(row)` | row | `{ ok, missing[] }` |
| `canonicalSnapshot(day, occasions, climate, token)` | frozen inputs | object hashed for `facts_hash` |
| `factsHash(snapshot)` | snapshot | sha256 hex |
| `occasionTitle(row)` | occasion | `label` or `kind` |
| `fillCaptionCreate(row, spec, voice, context, ledger)` | thin row | stamped fields including `facts_hash`; status `requested` **or** `approved` on a passing override |
| `acceptGeneration(raw, row, ledger, voice)` | model output | `{ ok, text, reasons[], uniqueness_score }` |
| `ledgerRows(rows, selfKey)` | all trip captions, this subject key | rows with non-empty `text` and a different `subject_key` |

`LEGAL_TRANSITIONS` copy the artwork table in `D:\projects\tripplanner\host\pb_hooks\artwork_prompt_lib.js:33–39`, including `generating → approved`, plus two caption-only pairs: `review → requested` (dirty coalesce) and `approved → superseded` (newer approved wins).

Provenance fields (eight, parallel to **Brief 08 K14**):

1. `prompt`
2. `prompt_hash`
3. `prompt_version`
4. `voice_version`
5. `provider_id`
6. `model_id`
7. `seed`
8. `params_json`

A row without all eight cannot reach `approved`. `text` and `text_hash` are also required on `approved`, but they are outputs, not frozen prompt provenance.

**Override create (K17).** If `prompt_override` is non-empty, `fillCaptionCreate` does **not** build a writer prompt for a model. It runs `punctuate` and `uniquenessCheck` on the override. On fail it returns `{ ok: false, errors }`. On pass it returns status `approved` (or `review` if the request flags include `hold`), `prompt_source: "override"`, `text` / `text_raw` / `text_hash` filled, `provider_id: "none"`, `model_id: "kelby-override"`, `params_json: {"source":"override","timeout_ms":0}`, and a seed from `seedFor` so the row still has the eight provenance fields. `prompt` stores the punctuated sentence (there is no model prompt). The create hook writes that status directly. That is an initial status, not a `requested → approved` update. The worker's `pickRequested` skips any row with non-empty `text` or `prompt_source === "override"`.

`prompt_source` has two values only: `override` and `derived`. There is no `curated` source. A signed facts token is a fact, not a caption.

### Writer prompt template (`prompt_version` 1)

Fixed assembly. Any wording change raises `prompt_version`.

```
Write one handwritten journal sentence for a polaroid foot.

Voice: {voice.speaker}. {voice.register}. {voice.form}. {voice.address}.
Slot: {slot} — {slots[slot]}.
Facts: {kind}, {date}, day {day_index} of the trip, {sea_run if sea}, {climate words}, {distinctive token}.
Events today (pick at most one if useful, do not list them): {up to 4 titles}.
Place names (do not start with these, do not use them as the first two words): {place_tokens}.
Do not use: {banned_stems}.
Other days already say (do not echo): {up to 8 shortest ledger lines}.
Reply with the sentence only.
```

`max_tokens` is 24. `stop` is `["\n"]`. Temperature is in `params_json` (default 0.7). `timeout_ms` is in `params_json` (default **15000**). Seed is the row seed.

### Punctuation post-process

`punctuate(raw)` is deterministic:

1. Take text up to the first newline.
2. Strip wrapping quotes and whitespace.
3. Drop a second sentence if the model emitted two.
4. Find the first alphabetic character. Uppercase it. **Lowercase every other letter.** Spaces and the terminal punct stay.
5. If the last character is not `.`, `!`, or `?`, append `.`.
6. Collapse internal whitespace to one space.
7. Fail (do not throw) if the result is empty.

Examples:

- `the morning we went ashore` → `The morning we went ashore.` (27 characters)
- `THE WATER IS QUIET` → `The water is quiet.`

This function is unit-tested against the 17 current fixture notes so the format rule is pinned before any model runs.

### Uniqueness gate

`ledgerRows(rows, selfKey)` keeps a row when all of these hold:

- `trip` matches (caller already scoped the query)
- `subject_key !== selfKey` (a `--retry` of Halifax is not compared to the published Halifax line)
- `text` is non-empty after trim (skip `requested` / `generating` with no sentence yet)
- `status` is `requested`, `generating`, `review`, `approved`, or `published`

Empty n-gram sets never enter Jaccard as 0/0. `jaccard` returns 0 if either set is empty. Opening bigram is only compared when both sides have at least two words.

Checks, all required:

| Check | Fail when |
|---|---|
| Empty | `punctuate` returned empty |
| Words | word count < 4 or > 6 |
| Chars | character count > 28 |
| Place opener | after normalize, strip a leading `the` / `a` / `an`; then the first remaining word, or the first two remaining words joined, equals a place token |
| Prefix stem | normalized text starts with a `banned_prefix_stems` entry |
| Anywhere word | any normalized word is in `banned_anywhere_words` |
| Opening bigram | first two normalized words equal any ledger row's first two (both sides ≥ 2 words) |
| Trigram Jaccard | Jaccard of word 3-grams > **0.34** against any ledger row |
| Char 4-gram Jaccard | character 4-gram Jaccard > **0.55** against any ledger row |

`uniqueness_score` is the **max** of the word-3-gram Jaccard and the char-4-gram Jaccard against the worst ledger peer. 0 if the ledger is empty or both Jaccards are 0.

**Uniqueness miss (same lease).** The worker does **not** write `text`. It persists `attempt` (raised), `seed` (new), `error` (named reasons), and `uniqueness_score` on the **same** row. Status stays `generating`. Then it retries. After 5 uniqueness attempts it writes `failed`. `caption.pb.js` must allow `attempt`, `seed`, `error`, `uniqueness_score`, `provider_fails`, and lease fields while `status === "generating"`. It must not allow `prompt` / `prompt_hash` edits after create.

**Provider error (same lease).** Timeout, connection fail, or empty model body increments `provider_fails` and does **not** bump `attempt` or `seed`. After 3 provider failures the row goes `failed` with `error` naming the provider. A uniqueness miss and a provider error do not share a budget.

`ngrams_json` stores the accepted word 3-grams so a later check does not re-tokenize history. It is audit data, not a second source of truth.

### Job lifecycle

```mermaid
stateDiagram-v2
  [*] --> requested : model path
  [*] --> approved : override, gates pass, no --hold
  [*] --> review : override, gates pass, --hold
  requested --> generating : worker leases
  generating --> approved : gates pass and not --hold
  generating --> review : gates pass and --hold
  generating --> failed : provider error or gates exhaust
  generating --> requested : lease expiry
  review --> requested : dirty coalesce restamp
  review --> approved : Kelby approves
  review --> rejected : Kelby rejects
  approved --> published : export writes the bundle
  approved --> superseded : newer approved for same key
  published --> superseded : a newer approved row wins
```

Create-with-override may **start** at `approved` or `review`. That is an initial status. An **update** `requested → approved` stays illegal (Seam 4).

A retry is a **new row** with `supersedes` set and `attempt` raised, except for the in-lease uniqueness retries above, which stay on the same row and persist `attempt` and `seed` after every miss. In-lease retries exist so five near-misses do not create five rows. A terminal `failed` or `rejected` is a new-row retry through `caption-request.mjs --retry`.

`trip` is required. The hook stamps it from the day. Partial unique index — **pending only** (**K25**). Artwork's `idx_artworks_live` still treats `approved` as unique-live. Captions cannot: last-good `approved` must sit beside a refresh `requested`. PocketBase 0.39 rejects `WHERE IN`. Use `!=` for every status that is not pending:

```
CREATE UNIQUE INDEX idx_captions_pending ON captions (trip, subject_key, role)
  WHERE status != 'rejected' AND status != 'failed'
    AND status != 'superseded' AND status != 'published'
    AND status != 'approved'
```

That leaves at most one of `requested` / `generating` / `review`. `approved` and `published` may coexist with that pending row. If migrate rejects a relation column in the index, add required text `trip_id` and index `(trip_id, subject_key, role)` instead. Do not leave `trip` optional.

When the refresh row reaches `approved`, the worker (or export) writes the older `approved` / `published` to `superseded`. Add `approved → superseded` to `LEGAL_TRANSITIONS` for that write. Two current `approved` rows for one key is a defect.

### Sequence

```mermaid
sequenceDiagram
  participant Occ as occasions
  participant Days as days
  participant Enq as pipeline engine
  participant PB as captions
  participant W as caption-worker.mjs
  participant E as export-caption-bundle.mjs
  participant C as FixtureTrip / CaptionChannel

  Occ->>Enq: create / update / delete
  Days->>Enq: create / update
  Enq->>Enq: loadDaySnapshot + facts_hash
  alt hash unchanged
    Enq-->>Enq: no-op
  else pending row exists
    Enq->>PB: restamp facts_json, facts_hash, prompt, seed
  else approved or published hash differs
    Enq->>PB: new requested, supersedes last-good
  else none
    Enq->>PB: new requested
  end
  Note over C: last-good text stays on screen
  W->>PB: lease requested to generating
  W->>Days: reread day plus occasions
  W->>W: generateLoop from that snapshot
  W->>PB: approved or failed
  E->>PB: list approved plus published
  E->>C: bundle and/or channel last-good
```

Offline: the phone does not call the model. Event edits stay in the local store until sync. After a successful `days` / `occasions` sync, the after-write hooks above fire once per row. Several writes in one burst restamp the same pending row (**K25**). The worker then sees A+B (**K24**).

The mermaid is the network shape. **`generateLoop` is this algorithm.** Do not nest a provider-fail loop inside a uniqueness loop.

1. While `attempt` ≤ 5 and `status === "generating"`:
2. **Reread** `loadDaySnapshot(dayId)`. Compute `facts_hash`. If it differs from the hash this attempt was going to use, persist `facts_json`, `facts_hash`, prompt, and a new seed. That is not a uniqueness miss and not a `provider_fails` bump.
3. Call `generate({ prompt, seed, stop, timeout_ms })`.
4. On timeout, empty body, or connection fail: persist `provider_fails++`, keep the same `seed`. If `provider_fails` ≥ 3, write `failed` and stop. Last-good caption on any older row is untouched. Else go to step 2.
5. On raw text: `punctuate` then `uniquenessCheck` (ledger still excludes this `subject_key`, so a refresh is not compared to the day's own previous sentence).
6. If the gate passes: **reread snapshot again**. If `facts_hash` moved, go to step 2. Else write `text` and provenance; set `approved`; mark the older same-key `approved`/`published` `superseded`. If and only if `--hold`, set `review` instead. First Escape batch does not pass `--hold`. Stop.
7. If the gate fails: persist `attempt++`, a new `seed`, `error`, and `uniqueness_score`. Do **not** increment `provider_fails`. Go to step 2.
8. After 5 uniqueness misses, write `failed` and stop. Last-good remains.

A uniqueness miss is one `generate` plus a new seed. A snapshot move is a restamp, then another `generate`, and does not burn the uniqueness budget.

### Polaroid geometry (the length law)

`D:\projects\tripplanner\client\qml\Theme.qml` sets `phoneWidth: 400` and `polaroidWidthRatio: 0.835`.

- Photo block width = 400 × 0.835 = 334
- Polaroid width = 334 − 10 = 324
- Caption width = 324 − 28 = **296 px** (`JournalPhoto.qml:46`)
- Font = Dancing Script 20 px, single line, `ElideRight`

A script capital is wide. 296 / 12 ≈ 25 characters is comfortable. The current Halifax note is 26 characters without a period. Punctuated it is **27** characters. **28 is the reject ceiling.** Do not add `wrapMode`. A second line would grow the polaroid and break look-lock. The char count is the automated gate. PR 7 adds a look-lock crop of the longest approved line so elide is measured, not guessed.

### Client binding (this slice)

Do **not** reuse `FixtureTrip::loadManifest`. That function clears `m_manifest` and fills `ArtworkEntry` from `file` / `w` / `h` / `sha256` (`D:\projects\tripplanner\client\FixtureTrip.cpp:145–169`). Reuse would destroy the artwork map.

Add:

- `CaptionEntry { QString text; QString sha256; QString subjectKey; }`
- `bool loadCaptionsManifest(const QString &path)`
- `CaptionEntry captionEntry(const QDate &date) const` — key is `date.toString("yyyy-MM-dd")`
- QRC path `:/qt/qml/TripPlanner/assets/captions/captions_manifest.json`

`FixtureTrip::instance()` calls `loadCaptionsManifest` next to the existing `loadManifest` call (`FixtureTrip.cpp:34`). Bad JSON or a missing file leaves the captions table empty, returns false, emits `tripChanged`, and does not crash. Artwork load is unchanged.

`TodayViewModel::postcardCaption()` becomes (**K26**):

1. Channel last-good text for the visible date (PR 6b). In-flight refresh does not clear this.
2. Else `captionEntry` from the bundle (`yyyy-MM-dd`).
3. Else `postcardNote`.
4. Else empty.

PR 6 implements steps 2–4 only. PR 6b inserts step 1 using the same `ArtworkTransport` as postcards (`D:\projects\tripplanner\host\ArtworkTransport.h`). New type `CaptionChannel` beside `ArtworkChannel`. Same `TP_URL` / editor login. It lists `captions` for the visible day's `subject_key`, prefers `approved` then `published` with non-empty `text`, caches that string under app data (mirror `ArtworkCache` names, not files of pixels). Failed or pending rows do not replace last-good. QML is unchanged: `text: Today.postcardCaption`. No new string literal. No second Network stack.

The Brief 06 client cannot add, edit, or delete occasions today. A client dirty-queue (batch offline event edits, then one `ensureHeroCaption` after sync) lands with the first event-edit surface. Server hooks still coalesce those writes when they reach `:8091`.

Manifest shape:

```json
{
  "bundle_version": "2026.08.14.1",
  "voice_version": "2026.08.1",
  "entries": {
    "2026-09-28": {
      "text": "The morning we went ashore.",
      "words": 5,
      "chars": 27,
      "sha256": "…",
      "caption_id": "…",
      "subject_key": "days:2026-09-28"
    }
  }
}
```

`bundle_version` uses the same `<UTC date>.<n>` rule as the artwork manifest.

Look-lock and `tst_theme.qml` pin the exported Halifax bundle string (`Three wet cool town walk.`). `postcardNote` remains the fallback when the bundle has no date.

---

## API and interface changes

### No client HTTP in this slice

No new type under `D:\projects\tripplanner\host\` in this slice's first PRs. Brief 06b already links `Qt6::Network` for artwork and captions. This slice adds no Network outside that exception and no `:8091` in QML. `CLAUDE.md` records the 06b exception. `CaptionChannel` landed in PR 6b.

### Tools

| File | Role |
|---|---|
| `D:\projects\tripplanner\host\tools\sync-caption-voice.mjs` | Pack twin gate. Copy `sync-artwork-styles.mjs`. |
| `D:\projects\tripplanner\host\tools\sync-caption-facts.mjs` | Facts twin gate. |
| `D:\projects\tripplanner\host\tools\caption-request.mjs` | Create rows. `--subject days:<id>`, `--trip <id>`, `--retry`, `--override "…"`, `--hold`. Override is the finished sentence (K17), not an artwork-style prompt. |
| `D:\projects\tripplanner\host\tools\caption-request-lib.mjs` | Pure cores. Tests call functions, not a shell. |
| `D:\projects\tripplanner\host\tools\caption-worker.mjs` | dad2023. Poll, lease, generate, gate, approve or fail. Skips override rows. `--hold` is caption-only. |
| `D:\projects\tripplanner\host\tools\caption-worker-lib.mjs` | Pure lease / attempt / accept helpers. |
| `D:\projects\tripplanner\host\tools\caption-providers\index.mjs` | `getProvider(id)`. Unknown id → named error. |
| `D:\projects\tripplanner\host\tools\caption-providers\ollama-local.mjs` | Default writer. |
| `D:\projects\tripplanner\host\tools\caption-providers\ollama-http.mjs` | Thin `fetch` wrappers. **Exclude from coverage** the same way `comfy-http.mjs` is excluded. |
| `D:\projects\tripplanner\host\tools\caption-providers\fake.mjs` | Tests. Returns scripted text. |
| `D:\projects\tripplanner\host\tools\caption-review.mjs` | `--summary`, `--list`, `--approve`, `--reject --note`. |
| `D:\projects\tripplanner\host\tools\export-caption-bundle.mjs` | Approved → manifest. Marks `published`. Supersedes older live rows. |
| `D:\projects\tripplanner\host\tools\caption-reproduce.mjs` | Rebuild prompt hash. No claim of bit-identical model output. |

Flags on the worker: `--max-captions`, `--lease-minutes` (default 10), `--provider ollama-local`, `--hold`, `--interval-seconds`. `--hold` default is off. First Escape batch does not pass it (**Q4**). `--hold` does not exist on the artwork worker. Parse it in `caption-worker-lib.mjs`, not by copying `parseWorkerFlags`.

Environment:

| Name | Role |
|---|---|
| `TP_URL` | PocketBase |
| `TP_WORKER_EMAIL` / `TP_WORKER_PASSWORD` | Reuse the artwork editor user (**Q5** decided). |
| `TP_CREATED_BY` | Request tool |
| `TP_OLLAMA_URL` | Default `http://127.0.0.1:11434` when the worker is on dad2023 |

The client never reads these.

### Provider interface

```js
async function generate({ prompt, seed, max_tokens, stop, params })
// -> { text: string, model_id: string, params: object }
```

No image bytes. No ComfyUI graph.

`ollama-local` posts to `POST {base}/api/generate`. **`stop` sits on the body, not inside `options`.** Ollama reads it there.

```json
{
  "model": "llama3.2:3b",
  "prompt": "…",
  "stream": false,
  "stop": ["\n"],
  "options": { "seed": 123, "temperature": 0.7, "num_predict": 24 }
}
```

`params_json` on the row includes `timeout_ms: 15000` (default). The HTTP wrapper must fail the attempt when the call exceeds that budget. Named error `provider timed out`. No hang. Artwork ComfyUI uses 600000 ms (`sdxl-comfyui.mjs:188`); captions do not copy that number.

HTTP wrappers live alone in `ollama-http.mjs`. Decisions (`buildGenerateBody`, `classifyGenerateResult`, `nextProviderRetry`) live in pure helpers in `ollama-local.mjs` or `caption-worker-lib.mjs`. The server gate adds `--test-coverage-exclude=host/tools/caption-providers/ollama-http.mjs` only.

PR 4 adds a mocked-HTTP test of `ollama-local.mjs`: `stop` is on the body, `timeout_ms` fires, `seed` is forwarded. Live Ollama is not required to merge.

---

## Data model changes

### Migration `011_captions.js`

`define("captions", "T1", [ … ])` from `D:\projects\tripplanner\host\pb_hooks\collection_rules.js`. Collection count +1. Migration count +1.

| Field | Type | Notes |
|---|---|---|
| `subject_collection` | text, max 64, required | Must be a key of `CAPTION_OF` |
| `subject_id` | text, max 32, required | The `days` id |
| `subject_key` | text, max 160, required | `days:YYYY-MM-DD` |
| `role` | text, max 32, required | `hero` |
| `trip` | relation → `trips`, **required** | Uniqueness domain. Hook stamps it from `days.trip`. |
| `status` | select | `requested`, `generating`, `review`, `approved`, `published`, `rejected`, `failed`, `superseded` |
| `facts_json` | text, max 4000 | Allow-listed facts + derived context + occasion titles. Restamped on coalesce. |
| `facts_hash` | text, max 64, required after create stamp | sha256 of `canonicalSnapshot`. Invalidation key. No separate `stale` field. |
| `prompt` | text, max 2000 | Writer prompt |
| `prompt_override` | text, max 200 | Kelby's finished sentence, if any. This **is** the caption, not a prompt. Source becomes `override`. |
| `prompt_source` | text, max 16 | `override` or `derived` only. No `curated`. |
| `prompt_hash` | text, max 64 | |
| `prompt_version` | number | |
| `voice_version` | text, max 32 | |
| `provider_id` | text, max 64 | |
| `model_id` | text, max 160 | |
| `seed` | number | |
| `params_json` | text, max 2000 | |
| `text_raw` | text, max 200 | Model output before punctuate |
| `text` | text, max 80 | Display sentence |
| `text_hash` | text, max 64 | sha256 of `text` |
| `ngrams_json` | text, max 1000 | Accepted word 3-grams |
| `uniqueness_score` | number | Max of word-3-gram Jaccard and char-4-gram Jaccard against the worst peer |
| `attempt` | number | Uniqueness attempts only |
| `provider_fails` | number | Provider errors. Does not change `seed`. |
| `supersedes` | text, max 32 | |
| `error` | text, max 500 | |
| `review_note` | text, max 500 | |
| `lease_expires` | date | |
| `lease_token` | text, max 64 | Compare-and-swap, same as artworks |

No `file` field. Down migration deletes `captions` only.

`prompt_override` here is a **finished caption** Kelby typed. See **K17** and the override create path above. It is not an artwork prompt. Agents must not pass this flag.

### Catalog and hooks

| File | Change |
|---|---|
| `D:\projects\tripplanner\host\pb_hooks\catalog.js` | Add `CAPTION_OF`. Add `captions: "assertCaptionSubjectScope"` to `AFTER_WRITE`. Do not add `captions` to `PARENT_OF`. Do not add `hero` to `ARTWORK_OF.days.roles`. |
| `D:\projects\tripplanner\host\pb_hooks\after_write_lib.js` | `assertCaptionSubjectScope` — clone of `assertArtworkSubjectScope` against `CAPTION_OF`. |
| `D:\projects\tripplanner\host\pb_hooks\scope_lib.js` | Thin wrapper `assertCaptionSubjectScope` that requires the after-write body. Add the name to `AFTER_WRITE_IMPL`. Without this, every captions write throws `"catalog AFTER_WRITE names unknown check"`. |
| `D:\projects\tripplanner\host\pb_hooks\caption_lib.js` | New. Pure. Spec-injected. |
| `D:\projects\tripplanner\host\pb_hooks\caption_voice_pack.js` | Generated twin. |
| `D:\projects\tripplanner\host\pb_hooks\caption_facts_pack.js` | Generated twin. |
| `D:\projects\tripplanner\host\pb_hooks\caption.pb.js` | New. Thin. On create, resolve snapshot/hash/prompt (or the override path) and stamp versions. On update, `nextStatusAllowed` + `provenanceComplete`. Allow `attempt` / `seed` / `error` / `uniqueness_score` / `provider_fails` / `facts_json` / `facts_hash` / `prompt` restamp while `requested` or `generating`. Freeze provenance at `approved`. `review → requested` is legal only for a dirty coalesce. `approved → superseded` is legal when a newer approved row wins. Load the lib inside the callback. |
| ~~`host\pb_hooks\days_caption_lib.js`~~ → `host\pb_hooks\pipeline\` | Superseded 2026-08-22. Pure enqueue/coalesce — `canonical` compare, find pending, restamp or create retry — is now `coalesce.decide` under `coalescePolicy: "restamp-and-supersede"`. It still **does not** treat `approved` as a skip; artwork's opposite policy is `skip-if-live`. |
| ~~`host\pb_hooks\days_caption.pb.js`~~ → `host\pb_hooks\derive.pb.js` | Superseded 2026-08-22. `onRecordAfterCreateSuccess` / `AfterUpdateSuccess` on `days` still fire, from the one wired half. After-success so the day has an id. |
| ~~`host\pb_hooks\occasions_caption.pb.js`~~ → `CAPTION_OF.days.dirtySignals` | Superseded 2026-08-22. After create/update/**delete** success on `occasions`, the engine resolves the dirty signal to the parent `day` and enqueues for that day. Delete still dirties the parent day; `derive.pb.js` registers delete for exactly this reason. |

These hooks are in this brief (PR 3b), not later work. Artwork still enqueues sea days (`days_request.test.js:97–117`). Caption hooks must too. A burst of three occasion writes restamps one pending row. The request tool uses the same coalesce helper: a second `--subject` for a pending key restamps; it does not refuse as a live duplicate.

### Access contract

Add one row to `D:\projects\tripplanner\docs\access-control-contract.md` **§5 Machinery**, immediately after the `artworks` row (line 240):

| Collection | Template | Notes |
|---|---|---|
| `captions` | T1 | Brief 09. Polymorphic subject (`subject_collection` + `subject_id`). Not in `PARENT_OF`. Client / tool supplies `scope`. `AFTER_WRITE` `assertCaptionSubjectScope`. Members read the sentence. Editors write. |

---

## Alternatives considered

### A1. Cloud LLM (OpenAI / Anthropic / similar)

| | |
|---|---|
| **Claim** | Best prose. Least local ops. |
| **Cost** | Tokens, an account, and a network path for every retry. Facts leave the tailnet. |
| **Verdict** | **Reject (K1).** Cloud tokens for images were declined. Captions are smaller than images, but the privacy and ops stance is the same: dad2023 already exists. A 3B local model is enough for 4–6 words if the pack and the gate do the hard work. |

### A2. ComfyUI as the writer (diffusion text, or a vision node)

| | |
|---|---|
| **Claim** | One host, one worker, one queue. "Look at the image, write the line." |
| **Cost** | Painted words violate **Brief 08 K9**. CLIP/BLIP restates the landmark and opens with the place. Caption jobs wait on image jobs. Sea days with only a plate get no line. |
| **Verdict** | **Reject as writer (K2).** Reject as v1 input (K3). A later brief may add an optional vision fact *after* uniqueness is proven without it. That fact would be a token ("grey water, low sky"), never a finished sentence. |

### A3. Pure templates, no model

| | |
|---|---|
| **Claim** | Fully deterministic. No Ollama. Easy tests. |
| **Cost** | Six sea days have the same kind and almost the same port_name. Templates will emit "A day at sea." or a thin permutation. Distinctive tokens in a facts pack already do most of the work — but assembling them by hand *is* agents writing content, which Kelby forbade. |
| **Verdict** | **Reject as the writer.** Keep templates only for the **writer prompt** and for punctuation. |

### A4. Put captions on `artworks` with `role = "caption"`

| | |
|---|---|
| **Claim** | No new collection. Unique index is already `(subject_key, role)`. |
| **Cost** | Artwork `subject_key` is stop-based; captions must be day-based. The worker writes files and talks to ComfyUI. `ARTWORK_OF` would grow a text role and a second style key. Image columns sit empty. Two uniqueness domains share one table. |
| **Verdict** | **Reject (K5).** A sibling collection is the smaller lie. |

### A5. Write approved text into `escape_day6.json` `postcardNote`

| | |
|---|---|
| **Claim** | Zero client loader work. ViewModel stays a pass-through. |
| **Cost** | Generated content overwrites the design fixture. Regeneration dirties git with 17 lines. Fallback disappears. The artwork path already taught us to keep a manifest beside the fixture. |
| **Verdict** | **Reject as the primary store (K16).** Keep `postcardNote` as fallback. Export a captions bundle. |

### A6. Client channel in this slice (06b for text)

| | |
|---|---|
| **Claim** | Live captions on the phone, like live postcards. |
| **Cost** | Unlocks more Network surface. The voice pack is not signed off. 17 lines fit in a 2 KB manifest. |
| **Verdict** | **Defer.** Name the channel. Do not build it until the Escape set is approved and the image channel is boring. |

---

## Security and privacy considerations

| Concern | Severity | Mitigation |
|---|---|---|
| Caption facts reach a third-party vendor | **High** if cloud; Low if local | **K1.** Ollama on dad2023. `CAPTION_OF.facts` plus `occasionFacts` (`id`, `label`, `kind`, `start`) are the allow list. No booking refs. |
| A traveler name or booking ref enters the prompt | Medium | Allow list only. Hook copies named fields. Tests assert a field outside the list is absent. |
| Scope leak: Scope C reads Scope A captions | **High** | T1 + `assertCaptionSubjectScope`. Same as artworks. |
| `memories.caption` confused with this pipeline | Medium | Different collection, T4, user capture. This brief does not touch it. |
| Push leaks a caption | Medium | **K20.** Generic notice text only. |
| Kelby override used by an agent | Medium | `--override` is documented as Kelby-only. The gate does not detect a human. Review `--list` is the control. |
| Model licence | Low | Voice pack requires a `license` string. Gate checks presence. **Q8** decided: record Llama Community for this family app. |
| Worker credentials | Medium | Existing dad2023 secrets path. Editor rights on the trip scope. Tailscale only. |
| Caption text is not a secret | Low | T1 is correct. It is itinerary colour, not a private journal. The real journal is `memories`. |

Threat model in one line: the writer may see itinerary facts that `CAPTION_OF` names, and nothing else; members of the trip scope may read the finished sentence; nobody else may.

---

## Observability

| Signal | Where |
|---|---|
| Pack drift | `sync-caption-voice.mjs` and `sync-caption-facts.mjs` PASS/FAIL in `D:\projects\tripplanner\tools\verify.ps1` |
| Queue | `caption-review.mjs --summary` — count per status |
| Worker line | id, subject key, attempt, seconds, worst Jaccard, result |
| Uniqueness reject | `error` on the row names each failed check |
| Bundle | Export prints published / superseded / skipped counts |
| Client | `tst_hero_chrome.cpp` pins the word cap. Manifest sha256 in `verify-ui.ps1` |
| Coverage | Server gate `all files` row, floor unchanged |

Do not log the full writer prompt at `info`. Log subject key, seed, attempt, and result. Prompt text is on the row for reproduce.

Latency target: one caption on CPU < 5 s. Seventeen days < 2 minutes plus retries. Storage: 17 rows of text. Negligible against artwork files.

---

## Rollout plan

### Stage 1 — packs and pure lib (no schema)

Voice pack, facts pack with **unsigned** tokens, twins, `caption_lib.js` (spec-injected, no `catalog.js` import), uniqueness and punctuation tests. Server gate gains the two sync calls and the pure tests. Coverage includes are generated from the tree. Collection count unchanged.

### Stage 2 — collection and hook

Migration `011_captions.js`, `CAPTION_OF`, `facts_hash`, pending-only unique index, `caption.pb.js`, `assertCaptionSubjectScope`, `scope_lib.js` wrapper. Integration tests against temp PocketBase. **No request tool here** (that is Stage 3 / PR 3).

### Stage 3 — request tool, coalesce hooks, worker, fake provider

`caption-request.mjs`, PR 3b day/occasion hooks, worker, lease, generate-time reread, fake provider, uniqueness retry. Gate stays green without Ollama. `ollama-http.mjs` excluded from coverage.

### Stage 4 — Ollama smoke

Install the locked model `llama3.2:3b` on CPU (**Q1**). Generate **one** day (or one scripted smoke subject). Confirm `stop`, `timeout_ms`, and a named connection error. Then run the Escape 17: distinctive facts are derived from the itinerary, so sea days do not wait on a paste.

### Stage 5 — export, client bundle, caption channel

`export-caption-bundle.mjs` writes the manifest. PR 6 loads it. PR 6b adds `CaptionChannel` on the 06b transport. Last-good stays on screen. Chrome pin becomes a cap. QML unchanged.

### Stage 6 — Escape 17 (PR 7)

Request 17 from the itinerary. Worker runs **without** `--hold`. Distinctive facts are derived; nobody pastes tokens. Rows that pass every gate write `approved` (**Q4**). Export. Look-lock crop of the longest line. Content-only. `caption-review.mjs --list` remains if Kelby wants to reject after the fact.

### Stage 7 — later channel (not this brief)

A `CaptionChannel` beside `ArtworkChannel`, same fake-HTTP tests, same idle-when-`TP_URL`-empty rule. Only after Stage 6 is boring.

### Rollback

- Client: delete or empty `captions_manifest.json`. Fallback `postcardNote` returns. No QML change to revert.
- Server: stop the caption worker. Leave rows in place. Down-migration deletes `captions` only if Kelby orders a schema rollback.
- A bad voice pack: revert the JSON, `--write` the twin, raise `pack_version`, request new rows with `--retry`. Old published rows stay until export supersedes them.

No feature flag in QML. The bundle presence *is* the flag.

---

## Test plan by seam

Every new test file is added to the explicit list in `D:\projects\tripplanner\tools\verify.ps1`. The gate does not glob.

### Seam 1 — pack twins (`host/tests/caption/voice_pack.test.js`, `facts_pack.test.js`)

Matching pair passes. `pack_version` drift fails. Content-hash drift fails. Missing twin names the path. Provider without `license` fails. A facts token over 4 words fails. A token that starts with a prefix stem fails. A token that contains `Canada` or `Spain` (trip-wide full country names) fails. A token that contains `Spanish` but not `Spain` passes the intersect (no stemmer). `signed: true` with an empty token fails. PR 1 fixtures are all `signed: false`.

### Seam 2 — `CAPTION_OF` (`host/tests/caption/catalog.test.js`)

Every key names a real collection. Every `facts` entry names a real field. `subjectKey` is `["date"]` for `days`. `ARTWORK_OF.days.subjectKey` is still `["country", "port_name"]` — pin the contrast so the two tables cannot silently merge. Every `AFTER_WRITE` name is an `AFTER_WRITE_IMPL` key, including `assertCaptionSubjectScope` (copy the artwork 1:1 test).

### Seam 3 — pure lib (`host/tests/caption/lib_punctuate.test.js`, `lib_unique.test.js`, `lib_prompt.test.js`, `lib_fill.test.js`)

| Case | Kind | Expect |
|---|---|---|
| `the morning we went ashore` | expected | `The morning we went ashore.` (27 chars) |
| `THE WATER IS QUIET` | expected | `The water is quiet.` |
| Already punctuated | edge | Unchanged terminal `.` |
| Two sentences | edge | First sentence only |
| Empty / whitespace | error | `ok: false` |
| 3 words | error | length fail (min 4) |
| 7 words | error | length fail (max 6) |
| 29 characters | error | length fail (max 28) |
| `We sat on the rail.` | expected | 6 words, 20 chars, pass |
| `The Halifax dawn.` | error | place opener after article strip |
| `New morning light.` | expected | pass — `New` is not a trip-wide token |
| `Crossing swell.` | error | this-day split of `Atlantic crossing` (on a crossing date) |
| `The stunning rock.` | error | anywhere-word `stunning` |
| Starts with `a day at` | error | prefix stem |
| Ledger row with empty `text` | expected | skipped; Jaccard not 0/0 |
| Same `subject_key` in ledger | expected | excluded |
| Either side has < 3 words | expected | word Jaccard 0 |
| Either side has < 4 chars | expected | char Jaccard 0 |
| Jaccard 1.0 vs other day | error | uniqueness fail |
| One shared trigram, 5-word lines | expected | pass (under 0.34) |
| Shared opening bigram | error | fail |
| Halifax climate band | expected | `["wet", "cool"]` |
| Same seed inputs twice | expected | same uint32 |
| Raised attempt | expected | different seed |
| Field outside allow list | expected | absent from prompt |
| Halifax frozen context | expected | exact writer-prompt string pinned |
| `captionDayIndex("2026-09-26", "2026-09-28")` | expected | 3. No import of `artwork_prompt_lib.js` |
| Override that fails uniqueness | error | create-time reject |
| Override that passes | expected | status `approved`, `prompt_source` `override`, no model prompt |
| Same snapshot twice | expected | same `facts_hash` |
| Occasion label edit | expected | hash changes |
| Occasion delete | expected | hash changes |
| Occasion add, sort by start | expected | titles ordered; hash stable for same set |
| Two occasions, swap ids only | expected | hash changes (ids are in the snapshot) |

### Seam 4 — hook (`host/tests/caption/integration_hooks.test.js`)

Editor creates a Scope A row. Scope mismatch → 400. Unknown subject → 400. Unknown collection → 400. Missing `trip` → 400. Scope change after create refused, including superuser. Member non-editor → 403. Incomplete provenance on an **update** to `approved` → 400. Illegal **update** `requested → approved` → 400. Create-with-override may **start** at `approved`; that is not a transition. Update while `generating` may write `attempt`, `seed`, `error`, `uniqueness_score`, `provider_fails`. Update while `generating` may not write `prompt`.

### Seam 5 — request tool (`host/tests/caption/integration_request.test.js`)

One row per day. Second call while `requested` restamps facts/hash/prompt; it does not create a second pending row. `--retry` / hash-mismatch on `approved` creates a new `requested` with `supersedes` set. Uniqueness does not compare to the same `subject_key`. `--trip` skips a day only when the live pending or last-good `facts_hash` still matches. `--override` that starts with the place name → refused. `--override` that passes creates `approved` with `text` set; `pickRequested` returns it in no list.

### Seam 6 — worker (`host/tests/caption/worker_queue.test.js`, `worker_lease.test.js`)

Fake provider returns a good line → `approved` (or `review` with `--hold`). `--hold` is parsed only by the caption worker. Zero text → `provider_fails++`, same seed; three times → `failed`; last-good on the older row remains. Duplicate of **other** days' ledger → persist `attempt`+new `seed`; five uniqueness misses → `failed`. Same-day previous caption is not in the ledger. **A uniqueness miss must not increment `provider_fails` and must not call `generate` again with the old seed.** Snapshot hash change mid-loop restamps and generates again; that does not bump `attempt`. Lease expiry returns to `requested`. `--max-captions 1` processes one row. Override row is never leased. Mocked HTTP on `ollama-local.mjs`: `stop` on the body, `timeout_ms` 15000 fires, seed forwarded.

### Seam 9 — invalidation and coalesce (`host/tests/caption/days_enqueue.test.js`)

| Case | Kind | Expect |
|---|---|---|
| One occasion add, no pending | expected | one new `requested`; `facts_hash` includes the new title |
| Three occasion writes, same day | edge | one pending row; final `facts_hash` includes all three titles |
| Occasion `start` change | expected | hash changes (`start` is in the snapshot) |
| Occasion `dress_code` change only | expected | hash unchanged; no-op |
| Approved row, new occasion | expected | new `requested` with `supersedes`; old `text` remains |
| Pending `generating`, another occasion write | edge | same row restamped; no second pending |
| Generate fail after refresh queued | error | last-good `approved` text still listed |
| Day never comes online | error | no generate; last-good (or bundle / `postcardNote`) still shown |

### Seam 7 — export (`host/tests/caption/export.test.js`)

One approved row → one manifest entry, sha256 matches. One `published` plus one newer `approved` for the same date → newer publishes, older `published` becomes `superseded` (the live index allows this pair). Two `approved` rows cannot exist. `review` is skipped. Stale manifest key removed and reported. Concatenate `published` + `approved` the way `D:\projects\tripplanner\host\tools\export-artwork-bundle-lib.mjs:70–71` does.

### Seam 8 — client (`client/tests/tst_fixture_trip.cpp`, `features/today/tests/tst_today_view_model.cpp`, `features/today/tests/tst_hero_chrome.cpp`)

`loadCaptionsManifest` + `captionEntry(QDate)` named. Manifest date `yyyy-MM-dd` hits → `postcardCaption` is `entry.text`. Miss → `postcardNote`. Bad JSON or missing file → fallback, no crash, artwork map intact. Word count of caption in `4..6`. Chars ≤ 28. Today chrome without caption stays a fixed pin. QML still binds `Today.postcardCaption`. Caption C++ has no `QNetwork`. No `http://` / `:8091` in QML.

---

## Gate changes

### `D:\projects\tripplanner\tools\verify.ps1`

1. Call `sync-caption-voice.mjs` and `sync-caption-facts.mjs` after the artwork sync.
2. Append the `host/tests/caption/*.test.js` files named above. The gate does not glob.
3. Coverage includes are generated from `host/pb_hooks/*.js` and `host/tools/**/*.mjs|cjs` (Phase 0 step 0.11). Do not hand-maintain that list. Add new tests to the explicit `$testFiles` list.
4. Exclude only `host/tools/caption-providers/ollama-http.mjs` (add to `$coverageExcludes` beside `comfy-http.mjs`).
5. Collection count +1. Migration count +1.
6. File stays ASCII only.
7. Synopsis becomes Briefs 01–09.

### `D:\projects\tripplanner\tools\verify-ui.ps1`

1. Keep the live no-network greps. Brief 06b already allows `Qt6::Network` under `host\` and `tst_artwork_channel`. Caption sources must not add Network outside that exception. Caption tools live outside `client\`.
2. Add a captions-manifest check: every entry has `text`, `sha256`, `subject_key`; sha256 matches `text`; word count in 4..6; char count ≤ 28; no place-name opener against that day's `portTitle` (article strip + accent strip; trip-wide full names only).
3. Do not require every fixture day to have an entry in v1. Missing keys use `postcardNote`.
4. Word-budget bind list unchanged. Chrome numeric pin moves per **K22**.

---

## Open questions

All nine are **decided** (Kelby 2026-08-14, or the document default he left in place).

| # | Question | Decision |
|---|---|---|
| **Q1** | Exact local model? | **Decided.** `llama3.2:3b` on CPU. Locked default. Pack `model_id` records it. |
| **Q2** | Sibling `captions` vs a `caption` role on `artworks`? | **Decided (document default).** Sibling collection. **K5**. |
| **Q3** | Bundle now vs a live 06b-style channel? | **Decided, then revised (K16 rev 4).** Bundle for look-lock (PR 6). Caption channel in **PR 6b**, reusing Brief 06b transport. Not a later brief. |
| **Q4** | First Escape batch: `--hold` or auto-`approved`? | **Decided.** Auto-approve. Worker success that passes every gate writes `approved`. `--hold` is optional for later batches. Default off. Not the first-batch path. |
| **Q5** | Reuse the artwork worker user? | **Decided (document default).** Reuse the artwork editor user on dad2023. |
| **Q6** | Read occasion labels in v1? | **Overruled 2026-08-14.** Occasion titles and ids are snapshot facts (**K23**). Detail sheet still out. |
| **Q7** | Brief number 09? | **Decided (document default).** Yes. 07 packing, 08 artwork, 06b image channel. |
| **Q8** | Llama Community licence? | **Decided (document default).** Record the string. Allowed for this family app. Revisit before a public store. |
| **Q9** | Who writes the 17 signed tokens? | **Overruled 2026-08-14.** Nobody pastes tokens. `deriveDistinctive` builds the fact from the itinerary (occasion titles, slot, sea-run, climate). Facts-pack `signed` tokens are unused leftover shape; PR 1 placeholders stay empty. PR 7 does not wait on a paste. |

No undecided question remains. **Q9** does not gate PR 7. The writer distinctive is derived. Server coalesce (PR 3b) hashes occasion titles.

---

## Risks

| Risk | Severity | Mitigation |
|---|---|---|
| Six sea days still sound the same | **High** | Derived sea-run distinctive + climate + opening-bigram ban + Jaccard. If the first batch still collides, thicken `deriveDistinctive`, not the prompt adjectives. |
| Model ignores the length cap | Medium | Gate rejects. Retry. `num_predict` is 24. |
| Model opens with the place anyway | Medium | `placeOpener` after article strip. This-day splits (≥ 4 letters) plus trip-wide **full** names. |
| Ollama not installed on dad2023 | Medium | Stage 3 is fake-provider green. Stage 4 is a smoke run, and it starts only after Stage 3 passes. `timeout_ms` 15000. Named connection error, no hang. |
| Chrome pin of 26 breaks | Medium | **K22.** Cap, not a fixed total that includes the caption. |
| Caption elides on the polaroid | Medium | Reject at 28 characters. Look-lock crop of the longest approved line in PR 7. Do not enable wrap. |
| Voice pack becomes a pile of finished captions | **High** | Gate fails a token > 4 words or a place-name token. Distinctive is derived, not pasted. PR 1 ships unsigned placeholders. |
| Agents invent the 17 tokens | **High** | Closed. Distinctive comes from the itinerary. Facts-pack tokens stay unsigned and unused. |
| Confusion with `memories.caption` | Low | Different collection. Named in this document and in the access contract. |
| Coverage floor from HTTP wrappers | Medium | Exclude only `ollama-http.mjs`, same pattern as `comfy-http.mjs`. |
| Offline burst floods 17 caption jobs | **High** | **K25** one pending row. Hooks restamp. Worker rereads. |
| Polaroid blanks while a refresh runs | Medium | **K26**. Last-good text stays until new `approved`. |
| Unique index blocks approved + requested | **High** | Pending-only index. `approved` excluded from the unique set. |

---

## References

| Path | Why |
|---|---|
| `D:\projects\tripplanner\CLAUDE.md` | TDD, coverage floor, two gates, PowerShell wrapper |
| `D:\projects\tripplanner\docs\design-brief-08-artwork.md` | Subject table, provenance, K9, pack twin, worker |
| `D:\projects\tripplanner\docs\design-brief-06b-artwork-channel.md` | Transport and channel shape PR 6b reuses |
| `D:\projects\tripplanner\host\pb_hooks\derive.pb.js` | After-success enqueue. Was `days_artwork.pb.js`, deleted 2026-08-22. |
| `D:\projects\tripplanner\host\pb_hooks\pipeline\coalesce.js` | Skip-if-live vs restamp-and-supersede — captions must **not** skip `approved`. Was `days_artwork_lib.js`, deleted 2026-08-22. |
| `D:\projects\tripplanner\host\pb_hooks\pipeline\descriptors.js` | `CAPTION_DESCRIPTOR` — every caption-only behaviour this brief names, as slots |
| `D:\projects\tripplanner\docs\access-control-contract.md` | T1; who reads a row |
| `D:\projects\tripplanner\docs\product-spec.md` §10, §14.3 | Journal vs this line; dad2023 generates |
| `D:\projects\tripplanner\docs\app-spec.md` (captions.txt) | Later book pack may reuse `text` |
| `D:\projects\tripplanner\host\pb_hooks\artwork_prompt_lib.js` | Pure lib to twin |
| `D:\projects\tripplanner\host\pb_hooks\catalog.js` | `ARTWORK_OF` / `AFTER_WRITE` model |
| `D:\projects\tripplanner\host\pb_migrations\010_artworks.js` | `define()` + partial unique index |
| `D:\projects\tripplanner\host\tools\artwork-request-lib.mjs` | Request shape to copy. **Do not copy override semantics.** |
| `D:\projects\tripplanner\host\tools\artwork-worker-lib.mjs` | Lease / worker to copy. **Do not copy `parseWorkerFlags` for `--hold`.** |
| `D:\projects\tripplanner\host\pb_hooks\scope_lib.js` | `AFTER_WRITE_IMPL` registry PR 2 must extend |
| `D:\projects\tripplanner\tools\verify.ps1` | Coverage includes generated from the tree; explicit `$testFiles` list |
| `D:\projects\tripplanner\features\today\TodayViewModel.cpp:354` | Pass-through to replace |
| `D:\projects\tripplanner\features\today\qml\JournalPhoto.qml:42` | Polaroid foot |
| `D:\projects\tripplanner\client\tools\word_budget_check.py` | CHROME allow list |
| `D:\projects\tripplanner\features\today\tests\tst_hero_chrome.cpp` | Word pin to split |
| `D:\projects\tripplanner\kit\data\packing_climate\packs\2026.08.1.json` | Climate facts, no new weather column |
| `D:\projects\tripplanner\host\tests\fixtures\reference-trip-data.js` | 17-day calendar |

---

## Revision summary

| Rev | Date | Change |
|---|---|---|
| 0 | 2026-08-14 | Initial draft. Local hybrid writer. Sibling `captions` collection. Per-day keys. Bundle delivery. Uniqueness ledger. |
| 1 | 2026-08-14 | Review pass. Override skips generate. `scope_lib.js` AFTER_WRITE. Uniqueness ledger tightened. Place opener + article strip. 28-char reject. Coverage floor. Unsigned facts tokens. Ollama `stop` + 15s timeout + split retry budgets. `(trip, subject_key, role)` index. Export published+approved. Sea-run formula. `loadCaptionsManifest`. Six sea days. Punctuate lowercases the rest. Climate cap two words. |
| 2 | 2026-08-14 | Trip-wide place tokens are full names only; this-day splits drop tokens under 4 letters. Worker `generateLoop` is a written algorithm (no nested mermaid). Override starts at `approved`/`review` on the state diagram. `captionDayIndex` is copied, not imported. Hard word cap is 6. Facts-pack example no longer claims `Spanish` equals `Spain`. Stages align with PRs; Escape 17 waits on Q9. |
| 3 | 2026-08-14 | Kelby rulings. **Q1** locked: `llama3.2:3b` on CPU. **Q4** locked: first Escape batch auto-approves; `--hold` optional later, default off. **Q9** locked: pipeline first, tokens later; Stages 1–5 unsigned; PR 7 waits on pasted tokens. **Q2 Q3 Q5 Q6 Q7 Q8** keep document defaults. Status: Reviewed — open questions answered. |
| 4 | 2026-08-14 | Kelby ruling: event add/edit/delete refreshes the hero caption; offline bursts coalesce to one generate from the latest snapshot. **K23–K27**. Q6 overruled. Pending-only unique index. `facts_hash`. Generate-time reread. Server hooks in PR 3b. CaptionChannel in PR 6b reuses 06b transport. Last-good never blanks. |
| 5 | 2026-08-14 | Kelby ruling: nobody pastes tokens. **Q9 overruled.** `deriveDistinctive` from itinerary (occasions, slot, sea-run, climate). Facts-pack tokens stay empty and unused. PR 7 is not blocked on a paste. |

---

## PR Plan

Each PR is independently reviewable and leaves both gates green. Tests land in the same PR as the code, written first.

### PR 1 — Voice pack, facts pack, and pure caption library

- **Title:** Add caption voice/facts packs and the pure caption library
- **Files:** `D:\projects\tripplanner\kit\data\caption_voice\packs\2026.08.1.json`; `D:\projects\tripplanner\kit\data\caption_facts\packs\2026.08.1.json`; `D:\projects\tripplanner\host\pb_hooks\caption_voice_pack.js`; `D:\projects\tripplanner\host\pb_hooks\caption_facts_pack.js`; `D:\projects\tripplanner\host\pb_hooks\caption_lib.js`; `D:\projects\tripplanner\host\tools\sync-caption-voice.mjs`; `D:\projects\tripplanner\host\tools\sync-caption-facts.mjs`; `D:\projects\tripplanner\host\tests\caption\voice_pack.test.js`; `D:\projects\tripplanner\host\tests\caption\facts_pack.test.js`; `D:\projects\tripplanner\host\tests\caption\lib_punctuate.test.js`; `D:\projects\tripplanner\host\tests\caption\lib_unique.test.js`; `D:\projects\tripplanner\host\tests\caption\lib_prompt.test.js`; `D:\projects\tripplanner\host\tests\caption\lib_fill.test.js`; `D:\projects\tripplanner\tools\verify.ps1`
- **Depends on:** none
- **Changes:** Twin gates. Spec-injected lib (no `catalog.js`). Punctuation, uniqueness, writer-prompt, override fill, and `fillCaptionCreate` with no PocketBase. Facts pack is 17 `signed: false` empty tokens. Collection count unchanged. Pins the 17 current fixture notes through `punctuate`. Pins a colliding sea-day pair as a uniqueness fail. Add the named tests to `$testFiles`. Coverage includes are generated from the tree.

### PR 2 — `captions` collection, catalog, and hook

- **Title:** Add the captions collection and create/update hook
- **Files:** `D:\projects\tripplanner\host\pb_migrations\011_captions.js`; `D:\projects\tripplanner\host\pb_hooks\catalog.js`; `D:\projects\tripplanner\host\pb_hooks\after_write_lib.js`; `D:\projects\tripplanner\host\pb_hooks\scope_lib.js`; `D:\projects\tripplanner\host\pb_hooks\caption.pb.js`; `D:\projects\tripplanner\host\tests\caption\catalog.test.js`; `D:\projects\tripplanner\host\tests\caption\integration_hooks.test.js`; `D:\projects\tripplanner\docs\access-control-contract.md` (§5 Machinery, after `artworks`); `D:\projects\tripplanner\tools\verify.ps1`
- **Depends on:** PR 1
- **Changes:** T1 `define()`. Required `trip`. Required `facts_hash`. **Pending-only** unique index `(trip, subject_key, role)` excluding `approved` and `published`. `CAPTION_OF` for `days` plus `occasionFacts`. `assertCaptionSubjectScope` body + `scope_lib.js` wrapper + `AFTER_WRITE_IMPL` entry. Hook stamps snapshot, hash, prompt, and seed; override create may start `approved`; generating updates may persist `attempt`/`seed`/`facts_hash`. Superuser cannot change scope after create. Pin that `ARTWORK_OF` subject keys did not move. `catalog.js` and `after_write_lib.js` are already measured.

### PR 3 — Request tool

- **Title:** Add caption-request for thin hero rows
- **Files:** `D:\projects\tripplanner\host\tools\caption-request.mjs`; `D:\projects\tripplanner\host\tools\caption-request-lib.mjs`; `D:\projects\tripplanner\host\tests\caption\integration_request.test.js`; `D:\projects\tripplanner\tools\verify.ps1`
- **Depends on:** PR 2
- **Changes:** `--subject`, `--trip`, `--retry`, `--override`, `--hold`. Pending key restamps; it does not create a second job. Hash-mismatch on `approved` is a `--retry`-shaped new row. Override that fails the gate is refused. Override that passes writes `text` and skips the worker. **Do not copy artwork override semantics.** Add the request tests to `$testFiles`.

### PR 3b — Day and occasion enqueue hooks

- **Title:** Coalesce hero-caption requests on day and occasion writes
- **Files:** as shipped in PR 3b — `days_caption_lib.js`, `days_caption.pb.js`, `occasions_caption.pb.js`. All three were deleted on 2026-08-22 and replaced by `D:\projects\tripplanner\host\pb_hooks\pipeline\` + `derive.pb.js` + `CAPTION_DESCRIPTOR`. `D:\projects\tripplanner\host\tests\caption\days_enqueue.test.js` survives with every assertion body unchanged, answered through `host/tests/caption/engine_adapter.js`. `D:\projects\tripplanner\tools\verify.ps1`
- **Depends on:** PR 2 (collection). May land with or after PR 3.
- **Changes:** After-success hooks on `days` and `occasions` (including occasion delete). `enqueueHeroCaption` no-ops on unchanged `facts_hash`, restamps one pending row, or creates a superseding `requested` when last-good hash differs. Seam 9 cases. Add enqueue tests to `$testFiles`. This PR is what stops a live editor from flooding jobs. The Brief 06 client still cannot edit events.

### PR 4 — Worker, fake provider, uniqueness retry

- **Title:** Add caption worker with a fake local provider
- **Files:** `D:\projects\tripplanner\host\tools\caption-worker.mjs`; `D:\projects\tripplanner\host\tools\caption-worker-lib.mjs`; `D:\projects\tripplanner\host\tools\caption-providers\index.mjs`; `D:\projects\tripplanner\host\tools\caption-providers\fake.mjs`; `D:\projects\tripplanner\host\tools\caption-providers\ollama-local.mjs`; `D:\projects\tripplanner\host\tools\caption-providers\ollama-http.mjs`; `D:\projects\tripplanner\host\tests\caption\worker_queue.test.js`; `D:\projects\tripplanner\host\tests\caption\worker_lease.test.js`; `D:\projects\tripplanner\host\tests\caption\provider.test.js`; `D:\projects\tripplanner\tools\verify.ps1`
- **Depends on:** PR 3
- **Changes:** Lease, **reread snapshot**, generate, punctuate, uniqueness retry with persisted `attempt`/`seed`, split `provider_fails`, default success → `approved` and supersede older same-key approved. Mid-loop hash change restamps and does not burn `attempt`. Optional caption-only `--hold` → `review` (not the first-batch path). Fake provider covers the queue. Mocked HTTP test: `stop` on the Ollama body, `timeout_ms` 15000, seed forwarded. `ollama-http.mjs` excluded from coverage. Add worker tests to `$testFiles`. Unknown provider id is a named error. Live Ollama is not required for merge.

### PR 5 — Review, export, reproduce

- **Title:** Add caption review, bundle export, and reproduce
- **Files:** `D:\projects\tripplanner\host\tools\caption-review.mjs`; `D:\projects\tripplanner\host\tools\caption-review-lib.mjs`; `D:\projects\tripplanner\host\tools\export-caption-bundle.mjs`; `D:\projects\tripplanner\host\tools\export-caption-bundle-lib.mjs`; `D:\projects\tripplanner\host\tools\caption-reproduce.mjs`; `D:\projects\tripplanner\host\tests\caption\export.test.js`; `D:\projects\tripplanner\client\assets\captions\captions_manifest.json` (empty `entries` object is legal); `D:\projects\tripplanner\tools\verify.ps1`
- **Depends on:** PR 4
- **Changes:** Approve refuses incomplete provenance. Export concatenates `published` + `approved` and supersedes the older published row. Reproduce checks `prompt_hash` only. Empty manifest file is fine; CMake/QRC add stays in PR 6. Add export tests to `$testFiles`.

### PR 6 — Client reads the captions bundle

- **Title:** Bind Today.postcardCaption to the captions manifest
- **Files:** `D:\projects\tripplanner\kit\TripData.h`; `D:\projects\tripplanner\client\FixtureTrip.h`; `D:\projects\tripplanner\client\FixtureTrip.cpp`; `D:\projects\tripplanner\features\today\TodayViewModel.cpp`; `D:\projects\tripplanner\features\today\TodayViewModel.h`; `D:\projects\tripplanner\client\tests\tst_fixture_trip.cpp`; `D:\projects\tripplanner\features\today\tests\tst_today_view_model.cpp`; `D:\projects\tripplanner\features\today\tests\tst_hero_chrome.cpp`; `D:\projects\tripplanner\client\tests\qml\tst_theme.qml` (only if the Halifax pin moves); `D:\projects\tripplanner\client\CMakeLists.txt`; `D:\projects\tripplanner\tools\verify-ui.ps1`
- **Depends on:** PR 5
- **Changes:** `loadCaptionsManifest` + `CaptionEntry` + QRC path. `instance()` loads it beside artwork. Keys `yyyy-MM-dd`. Chrome pin becomes a cap (**K22**). QML file not logically changed. No new Qt Network in this PR. `postcardNote` remains the miss path. Do not rewrite `escape_day6.json` notes. Do not reuse `loadManifest`.

### PR 6b — Caption channel and last-good text

- **Title:** Bind last-good hero captions through the artwork transport
- **Files:** `D:\projects\tripplanner\host\CaptionChannel.h`; `D:\projects\tripplanner\host\CaptionChannel.cpp`; `D:\projects\tripplanner\features\today\TodayViewModel.cpp`; `D:\projects\tripplanner\features\today\TodayViewModel.h`; `D:\projects\tripplanner\host\tests\tst_caption_channel.cpp`; `D:\projects\tripplanner\features\today\tests\tst_today_view_model.cpp`; `D:\projects\tripplanner\tools\verify-ui.ps1`
- **Depends on:** PR 6. Reuses `ArtworkTransport` / `QNetworkArtworkTransport` / `ArtworkSession` env. No new `find_package` Network.
- **Changes:** `CaptionChannel::ensureHeroCaption()` lists live text for the visible date. Last-good cache on disk. In-flight or `failed` does not clear the painted line. Fake transport tests: one add → poll new text; three scripted occasion writes then one list → one create POST; transport down → previous cache string. Client dirty-queue (offline edits) is specified here and implemented only when the first event-edit surface exists; until then server hooks (PR 3b) are the coalesce path.

### PR 7 — Live Escape captions (content only)

- **Title:** Export the 17 Escape hero captions into the client manifest
- **Files:** `D:\projects\tripplanner\client\assets\captions\captions_manifest.json`; the Halifax look-lock pin in `D:\projects\tripplanner\client\tests\qml\tst_theme.qml` and any chrome test that still names the old note; one look-lock crop of the longest approved line
- **Depends on:** PR 6, dad2023 Ollama with `llama3.2:3b` (**Q1** locked). Distinctive facts are derived from the itinerary. PR 6b is not required for the look-lock bundle.
- **Changes:** No new code path for export. Request 17. Worker runs **without** `--hold`. Passing rows write `approved` (**Q4**). Export. Update only the manifest and the Halifax copy pin. Look-lock crop of the longest line. This is the first time generated text enters the app. Not an ops fold of PR 5+6.

The live caption channel is PR 6b, not a later brief.

---

*End of Design Brief 09.*
