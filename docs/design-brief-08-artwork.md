# Design: Brief 08 — Generated Artwork (Postcard Hero and Beyond)

| Field | Value |
|---|---|
| **Document** | Design for Build Brief 08 — generated artwork subsystem |
| **Project** | TripPlanner — Android + Windows (Qt/QML/C++), PocketBase, offline-first |
| **Author** | Design agent (for Kelby, `kelbyvp@gmail.com`) |
| **Date** | 2026-08-13 |
| **Status** | Shipped (in-tree). Work order retired. |
| **Depends on** | Briefs 01–05 shipped on `:8091`. Brief 06 fixture client shipped. Brief 06b artwork/caption channel shipped. |
| **Immediate use** | The postcard hero image on the Today page, for a port or a place. |
| **Generic use** | Any row that declares a subject: an occasion, a day, a venue, a document, an album. |
| **Generation host** | dad2023 (RTX 4070). SERVER-2019 (Quadro P2000) never renders an image. |
| **Numbering** | The brief is number 08. Number 07 stays reserved for the packing recommender (**Kelby's ruling**, was Q1). |

This document locks the artwork subsystem, the network boundary, and how one postcard reaches Today. K table and PR Plan are the contract.

**Key Decision numbering:** all **K1–K20** below are **Brief 08** decisions. Cross-brief references
always use the full form, for example **Brief 05 K4**.

---

## Overview

The Today page shows a taped photograph. Today that photograph is a fixed asset:
`D:\projects\tripplanner\features\today\qml\JournalPhoto.qml` line 21 loads
`qrc:/qt/qml/TripPlanner/assets/hero-sea.jpg` for every day of the trip. Halifax, Ponta Delgada and
a mid-Atlantic sea day all get the same picture. The page promises a postcard and delivers wallpaper.

This brief builds a subsystem that renders a tailored image for a named subject. A port day gets a
Halifax postcard. A dinner occasion gets a dining-room plate. A document card gets an emblem. The
subsystem does not care which. It reads a small declarative table, derives a prompt from the
subject's own fields, renders on dad2023, waits for Kelby to approve, and writes the finished file
into a bundle the device already holds.

**Default stance (locked):** one new collection, one curated style pack, one pure prompt library, one
worker with a pluggable provider, and a human approval step before any image ships. The Qt client
never generates. Runtime GET is the shipped 06b channel. Store/sync is TDD Phase 3.

---

## Background and motivation

### Current state

| Piece | State |
|---|---|
| Today hero | One static asset for every day (`D:\projects\tripplanner\features\today\qml\JournalPhoto.qml` line 21) |
| Client assets | `D:\projects\tripplanner\client\assets\` holds `hero-sea.jpg`, `hero-cover.jpg`, and six plates under `placeholders\` |
| Client data path | `D:\projects\tripplanner\client\fixtures\escape_day6.json` → `FixtureTrip` → `TodayViewModel` → QML. The fixture day is **day 4, Halifax, Canada**, and it carries no day kind |
| Occasion images | The plates `occ_sete.png` and friends sit on disk. No fixture row names one, and the QRC holds none. Occasion artwork does not exist in the client today |
| Client network | Forbidden outside `host/` (06b exception, shipped). `verify-ui.ps1` still greps for `QNetwork` / `:8091` elsewhere |
| Server schema | 30 collections, all through `define()` in `D:\projects\tripplanner\host\pb_migrations\002_collections.js` |
| Curated packs | `kit/data/entry_rules/packs/` and `kit/data/cash_defaults/packs/` twin into `host/pb_hooks/*_pack.js`; `host/tools/sync-*.mjs` gates the drift |
| Generation policy | `docs\product-spec.md` §14.3 puts every image job on dad2023 and keeps the P2000 out of it |

### Why the subsystem must be generic

Three surfaces want tailored art before the ship sails:

1. **Today postcard** — one image per port day and per sea day.
2. **Occasion cards** — the rail on Today shows five occasions and three of them share a plate.
3. **Memories chapters** — `docs\product-spec.md` §8 opens each chapter with a hero image.

A per-surface generator would give three prompt builders, three storage rules and three review
paths. A subject abstraction gives one of each. The cost of the abstraction is one small table.

### Pain points this brief closes

1. **The hero image lies.** It shows the open ocean on a day the party walks around Halifax.
2. **No provenance.** Nobody can say which prompt produced a given asset, so nobody can regenerate it.
3. **No review step.** A generated image with six fingers or a garbled sign would reach the phone.
4. **No delivery path.** Brief 06 has no way to move a new image onto the device.
5. **Style drift.** Five skins and Jill's mockups define a look. Free-hand prompts will not hold it.

---

## Goals and non-goals

### Goals

1. **A subject abstraction.** Any row in any collection may declare that it wants artwork.
2. **A pure prompt library.** Subject facts plus a versioned style contract produce one prompt string, deterministically.
3. **A curated override.** A hand-written prompt beats a derived prompt whenever quality matters.
4. **A job lifecycle** with an explicit human approval step before publication.
5. **A pluggable provider.** A ComfyUI backend on dad2023 is the default. A second ComfyUI model, also on dad2023, is an alternate behind the same interface.
6. **Full provenance** on every stored image: model id, seed, prompt hash, prompt version, style version.
7. **An honest delivery path.** Approved images enter the client as build-time assets in Brief 08. Runtime download is the shipped 06b channel. Full store/sync is TDD Phase 3.
8. **A named fallback.** The Today page shows something correct when no artwork exists.
9. **Gate coverage.** Every seam gets expected, edge, and error tests, at 99% lines and 95% branches.

### Non-goals

- Generation on the phone or on SERVER-2019.
- Any network call from the Qt client outside `host/` (**Brief 06 K20**; 06b is the exception).
- Full product store/sync. That is TDD Phase 3. Runtime artwork GET is the shipped 06b channel.
- Visual try-on and garment editing (`docs\product-spec.md` §7.5). Different subject, different privacy rules, different brief.
- Face generation, likeness generation, or any use of a traveler's photograph as an input.
- Video, animation, or audio.
- Automatic publication without Kelby's approval.
- A second job queue for non-image work.

---

## Key decisions

| # | Decision | Rationale |
|---|---|---|
| **K1** | **One new collection: `artworks`.** Migration `010_artworks.js` (packing already took 009). | A file field on each subject collection gives no lifecycle, no provenance, and one migration per new subject type. |
| **K2** | **The subject reference is polymorphic:** `subject_collection` (text) plus `subject_id` (text). No typed relation. | PocketBase relations bind to one collection. A typed relation per subject type defeats the whole point of the abstraction. |
| **K3** | **`artworks` uses template T1** through the `define()` factory and the `RULES` map. No hand-written rules. `define()` and `RULES` live in `D:\projects\tripplanner\host\pb_hooks\collection_rules.js` (shipped name; not the 002 closure). Migration **010** requires that module. No rule string changes. | Members read, editors write. Packing owns 009. |
| **K4** | **`artworks` is not in `PARENT_OF`.** The client supplies `scope`. A new `AFTER_WRITE` check `assertArtworkSubjectScope` resolves the subject and requires equal scope. | `PARENT_OF` maps one field to one collection, so it cannot express a polymorphic parent. This is the non-parent path already used by `outfits` (**Brief 05 K4**). |
| **K5** | **A new declarative table `ARTWORK_OF` in `host\pb_hooks\catalog.js`** names, per subject collection, the fields the prompt reads, the artwork roles allowed, and the style key the subject uses. Aspect lives on the pack role, not in this table. | Same spirit as `PARENT_OF` and `AFTER_WRITE`. A new subject type is a table entry, never a new branch. |
| **K6** | **Style lives in a curated pack**, twinned exactly like entry rules and cash defaults: `kit/data/artwork_styles/packs/<version>.json` is the source of truth, `host/pb_hooks/artwork_style_pack.js` is the twin, `host/tools/sync-artwork-styles.mjs` gates the drift. **The pack holds several named postcard styles**, keyed by name, not one house style. **(Kelby's ruling, was Q2.)** Amended 2026-08-13: Kelby chose **Concept E**, so the four styles are journal-native paper-and-ink media — `journal-watercolour`, `journal-ink-wash`, `journal-gouache`, `journal-linocut` — not four unrelated print traditions. | The pattern already exists, already has a gate, and already carries a `pack_version`. Style version equals pack version, for every style the pack holds. Several named styles let the app vary its artwork while every image still reads as a postcard. |
| **K7** | **Prompt derivation is a pure function** in `host\pb_hooks\artwork_prompt_lib.js`. No database, no clock, no network, no randomness. | Same culture as `timeline_lib.js` and `cash_planner_lib.js`. A pure prompt is a testable prompt. |
| **K8** | **Prompt precedence, highest first:** (1) `prompt_override` on the artwork row, (2) a curated prompt in the style pack keyed by subject key, (3) the derived prompt. | Kelby beats the curator. The curator beats the algorithm. Every level is recorded on the row. |
| **K9** | **No words inside an image.** The style contract forbids rendered text, signs, captions and logos. Every caption is QML text. | Diffusion models write nonsense. Text in an image also bypasses the word-budget gate and the contrast gate. |
| **K10** | **The lifecycle lives on the `artworks` row**, in one `status` field: `requested → generating → review → approved → published`, with `failed` and `rejected` as terminal states. A retry is a **new row** that names the old one in `supersedes`. | One collection, one audit trail. A rejected image and its replacement stay separate rows, so the history survives. |
| **K11** | **A human approves every image before publication.** No automatic path from `review` to `approved`. | One rejected image costs one command. One bad image on the phone at sea costs the whole illusion. |
| **K12** | **The worker runs on dad2023 and polls `:8091` over Tailscale** as a dedicated service user with editor rights. It leases a row by writing `status` and `lease_expires`. | `docs\product-spec.md` §14.3. The worker is outside `client\`, so the client no-network gate stays clean. |
| **K13** | **The provider is an interface, not a vendor.** `generate({ prompt, negative, seed, width, height, params })` returns bytes plus metadata. Two providers are named, both against ComfyUI on dad2023: `sdxl-comfyui` (default) and `flux-comfyui` (alternate, hero images). **Only `sdxl-comfyui` is implemented in this brief** (**Q4**); the registry answers `flux-comfyui` with a named error. The row records `provider_id`. | Kelby must be able to swap the backend without touching the prompt layer or the schema. |
| **K14** | **Provenance is mandatory on publication:** `prompt`, `prompt_hash`, `prompt_version`, `style_version`, `provider_id`, `model_id`, `seed`, `params_json`. A row without all eight cannot reach `approved`. | Regeneration needs every one of them, including `params_json` to rebuild the graph. |
| **K15** | **The claim is a reproducible request, not a bit-identical image.** The record regenerates the exact prompt and the exact seed. Driver and library versions may still move a pixel. | Say the true thing. A promise of bit-identical output across upgrades is a promise nobody can keep. |
| **K16** | **Delivery in Brief 08 is a build-time bundle, for this fixture slice only.** `host/tools/export-artwork-bundle.mjs` writes approved images plus `artwork_manifest.json` into `D:\projects\tripplanner\client\assets\artwork\`. CMake compiles them into the QRC. **In the product, artwork is per-trip content that downloads to app data, not into the binary (Kelby's ruling, was Q8).** | The client cannot fetch. A build-time bundle is the only honest path that keeps Brief 06 rules intact, for the one trip this slice carries. A phone with several trips must not rebuild the app to add one. |
| **K17** | **The fixture names an artwork key, never a file path.** `FixtureTrip` reads `artworkKey` and `dayKind`; `TodayViewModel` exposes `heroSource`. QML binds to `heroSource` and computes nothing. The fixture carries neither key today, so the build brief adds both. | **Brief 06 K7**. The screen must not build a path or pick a fallback. `dayKind` is what tier 2 of **K19** selects on. |
| **K18** | **File names carry a content hash:** `<key>.<hash8>.webp`. A changed image is a changed name. | Cache busting for free, on device and in the QRC. No cache logic to write or test. |
| **K19** | **Three-tier fallback on Today:** approved artwork, then the bundled generic plate for `dayKind`, then a flat tinted plate behind the frame. Never a broken image and never a stretched image. | A missing file must not produce an empty frame under the tape. |
| **K20** | **A dark scrim sits under any text over an image**, and the contrast gate measures that text against the scrim, not against the photograph. **On Today the only text over the photograph is the passport stamp**, so the scrim sits behind the stamp. The postcard caption sits on the polaroid frame below the image and needs no scrim. | The contrast gate governs colour on every surface. An image is not an exemption. |

---

## Proposed design

### High-level architecture

```mermaid
flowchart TB
  subgraph server [SERVER-2019 :8091 - PocketBase]
    Subj[subject rows: days, occasions, places, documents]
    Art[artworks collection]
    Hook[artwork.pb.js thin]
    Lib[artwork_prompt_lib.js pure]
    Pack[artwork_style_pack.js twin]
  end

  subgraph gen [dad2023 - RTX 4070, ComfyUI headless]
    Worker[artwork worker]
    Local[sdxl-comfyui provider]
    Alt[flux-comfyui provider - named, not built]
  end

  subgraph dev [Kelby's box - plan time]
    Review[review CLI]
    Export[export-artwork-bundle.mjs]
  end

  subgraph phone [Qt client - offline, no network]
    Assets[client/assets/artwork + manifest]
    VM[TodayViewModel.heroSource]
    QML[JournalPhoto.qml]
  end

  Subj --> Hook
  Hook --> Lib
  Lib --> Pack
  Hook --> Art
  Worker -->|poll and lease| Art
  Worker --> Local
  Worker -.-> Alt
  Art --> Review
  Review --> Art
  Art --> Export
  Export --> Assets
  Assets --> VM
  VM --> QML
```

**The network boundary is the export step.** Everything to the left of `Export` may use the network.
Nothing to the right of it may. The Qt client reads files that a build already placed on disk.

### The artwork subject

An artwork subject is any row that the `ARTWORK_OF` table names. The row does not gain a field and
does not know about artwork. The table declares what artwork the row may have.

`D:\projects\tripplanner\host\pb_hooks\catalog.js` gains one export:

```js
ARTWORK_OF: {
  days: {
    roles: ["postcard"],
    facts: ["port_name", "country", "kind", "date"],
    subjectKey: ["country", "port_name"],
    style: "journal-watercolour",
  },
  occasions: {
    roles: ["card"],
    facts: ["label", "kind", "exposure", "dress_code"],
    subjectKey: ["kind"],
    style: "journal-ink-wash",
  },
}
```

**Amended 2026-08-13.** Kelby chose **Concept E** (travel journal) for the style pack, so every
style is now a journal-native paper-and-ink medium tuned to Concept E's tokens
(`D:\projects\tripplanner\client\docs\concepts\README.md:165`). The generated file is the
postcard's picture face only; `JournalPhoto.qml` draws the card border, the tape and the stamp.
`places` is dropped as a subject: it is T5 `{ scoped: false }`, so it has no `scope` for
`assertArtworkSubjectScope` to compare, and every port reaches the traveler through a scoped
`days` row. `occasions` collapses to `subjectKey: ["kind"]`, one image per kind (Q10).

| Key | Meaning |
|---|---|
| `roles` | The artwork kinds this subject may request. A role selects a size recipe from the pack. |
| `facts` | The subject fields the prompt may read, in prompt order. Nothing outside this list reaches a prompt. |
| `subjectKey` | The fields that build a stable curated-override key, for example `portugal/ponta-delgada`. |
| `style` | The style key this subject type uses, from the pack's `styles` table (**K6**). Every style is a postcard style, so the app varies its look without losing coherence. |

Aspect lives on the pack role (`pack.roles[role].aspect`), not on `ARTWORK_OF`. Add `occasions` when Stage 4 starts.

A new subject type is one entry in this table plus one style recipe in the pack. No new branch, no
new collection, no new migration.

**The `facts` list is a privacy control as well as a prompt control.** A field that the table does
not name cannot reach a provider. No provider therefore ever sees a booking reference, a document
number, or a traveler name. The list also bounds prompt derivation itself: `derivePrompt` reads only
the named fields, so the prompt stays a pure function of a fixed field set, never of the whole row.

### Prompt derivation

`D:\projects\tripplanner\host\pb_hooks\artwork_prompt_lib.js` — pure, no imports beyond the style pack.

| Export | Input | Output | Rule |
|---|---|---|---|
| `subjectFacts(collection, row, spec)` | names, plain row, table entry | ordered `{ name, value }[]` | Reads only fields in `spec.facts`. Skips empty values. Never throws on a missing field. |
| `subjectKey(collection, row, spec)` | as above | slug, for example `days:portugal/ponta-delgada` | Lower case, ASCII, hyphen separated. Stable across runs. |
| `derivePrompt(facts, style, context)` | facts, style recipe, context | `{ prompt, negative }` | Deterministic string build. Fact order fixed by the table. Role selects size only. |
| `resolvePrompt(row, spec, style)` | artwork row | `{ prompt, negative, source }` | Applies K8 precedence. `source` is `override`, `curated`, or `derived`. |
| `promptHash(prompt, negative)` | strings | sha256 hex | Same `stableStringify` discipline as `host/tools/sync-cash-defaults.mjs`. |
| `seedFor(subjectKey, role, promptHash, attempt)` | strings, integer | uint32 | Hash of the four inputs. Same inputs give the same seed. |
| `validateRequest(row, spec, style)` | row | `{ ok, errors[] }` | Role in `spec.roles`; subject collection known; role has a pack recipe; prompt non-empty. |
| `nextStatusAllowed(from, to)` | two status names | boolean | The lifecycle table below. Any other pair is false. |
| `provenanceComplete(row)` | artwork row | `{ ok, missing[] }` | The eight **K14** fields. |
| `reproduceCheck(row, spec, style, context)` | row | `{ ok, expected, stored }` | Rebuilds the prompt hash and compares it. |

**The status rules live in this library, not in the hook.** `artwork.pb.js` stays thin, so the
transition table and the provenance check must be pure and unit-tested. The design lists them
here for that reason.

**Assembly template (`prompt_version` 1).** Any wording or order change raises `prompt_version`.

```
prompt = [ subjectPhrase, contextPhrase, style.medium, style.composition,
           style.line, palettePhrase ]
         .filter(nonEmpty)
         .join(", ")
```

- `subjectPhrase` = each fact through `FACT_PHRASE`, empty dropped, joined `", "`.
- `contextPhrase` = `[context.season, context.timeOfDay]`, empty dropped, joined `", "`.
- `palettePhrase` = `"palette: " + style.palette.join(", ")`.

| Fact name | Rendered as |
|---|---|
| `port_name`, `country`, `name`, `label` | Value, unchanged |
| `kind` (day) | `port` → `a harbour town`; `sea` → `open ocean from a ship's rail`; `embark`/`disembark` → `a cruise terminal` |
| `kind` (occasion) | `dinner` → `a ship dining room`; `show` → `a theatre interior`; `pool` → `a sun deck`; `excursion` → `a shore excursion view`; `lunch` → `a harbour-side table`; `transit`/`other` → `""` |
| `exposure` | `indoor` → `interior light`; `outdoor` → `open air`; `mixed` → `""` |
| `dress_code` | Value, unchanged |
| `date` | `""` (season already carries the date) |
| Any other name | `""` |

**Halifax pin** (facts `port_name: "Halifax"`, `country: "Canada"`, `kind: "port"`, `date: "2026-09-29"`; role `postcard`; style `journal-watercolour`; context `{ season: "early autumn light", timeOfDay: "morning", skinFamily: "paper" }`):

```
Halifax, Canada, a harbour town, early autumn light, morning, loose watercolour and ink wash in a travel journal, one landmark, generous sky, low horizon, wide margin of bare paper, wet-edge bleed, fine pen underdrawing, soft edges, no border, palette: kraft paper, warm cream, journal navy, faded pen red, sea green-grey
```

If pack wording moves, this string moves with it and `prompt_version` rises.

**Context** carries the tailoring that does not live on the subject row:

| Context field | Source | Effect on the prompt |
|---|---|---|
| `season` | The subject date | "early autumn light" |
| `timeOfDay` | The occasion start, or the day kind | "morning", "late afternoon", "evening" |
| `skinFamily` | The style pack default, not the device | Palette words for the paper family or the dark family |

**Context is resolved by the caller and passed in.** The library reads no clock. A test supplies a
frozen context and asserts an exact prompt string.

**Skin note:** the device switches skins at run time, and one image cannot follow. The default skin,
Jill / Programme, wins. The style contract therefore targets the cream paper family, and the dark
skins carry the image behind their own scrim. Per-skin variants are named as a later option in **Q6**.

### The style contract

Style is a curated pack, not a constant in code.

- Source of truth: `D:\projects\tripplanner\kit\data\artwork_styles\packs\2026.08.1.json`
- Twin: `D:\projects\tripplanner\host\pb_hooks\artwork_style_pack.js`
- Gate: `D:\projects\tripplanner\host\tools\sync-artwork-styles.mjs`, called from `tools/verify.ps1`

Pack shape:

```json
{
  "pack_version": "2026.08.1",
  "prompt_version": 1,
  "styles": {
    "journal-watercolour": {
      "medium": "loose watercolour and ink wash in a travel journal",
      "palette": ["kraft paper", "warm cream", "journal navy", "faded pen red", "sea green-grey"],
      "line": "wet-edge bleed, fine pen underdrawing, soft edges, no border",
      "composition": "one landmark, generous sky, low horizon, wide margin of bare paper"
    },
    "journal-ink-wash": {
      "medium": "fine pen sketch with a single grey-blue wash on cream paper",
      "palette": ["cream paper", "journal navy", "warm grey", "one faded red accent"],
      "line": "sparse confident pen line, one wash layer, much bare paper, no border",
      "composition": "one subject, close view, plain ground, off-centre"
    },
    "journal-gouache": {
      "medium": "muted gouache study on toned kraft paper",
      "palette": ["kraft paper", "muted ochre", "journal navy", "sea green-grey", "chalk cream"],
      "line": "soft brush edges, visible paper tooth, matte and unvarnished",
      "composition": "one landmark, heavy weather, low horizon, quiet foreground"
    },
    "journal-linocut": {
      "medium": "one-colour block print pressed into cream paper",
      "palette": ["pen red", "cream paper", "journal navy"],
      "line": "carved strokes, visible tool marks, flat ink, slight registration shift",
      "composition": "one landmark, strong silhouette, plain ground, no border"
    }
  },
  "negative": "text, letters, signage, watermark, logo, people faces, hands, blur, HDR, neon, photo border, white frame, deckled edge, torn paper edge, adhesive tape, drop shadow, glossy, oversaturated",
  "roles": {
    "postcard": { "aspect": "3:2", "render": [1536, 1024], "deliver": [1080, 720] },
    "card": { "aspect": "4:3", "render": [1024, 768], "deliver": [720, 540] }
  },
  "curated": {},
  "providers": {
    "sdxl-comfyui": { "model_id": "sdxl-illustration-checkpoint + style LoRA", "license": "…" },
    "flux-comfyui": { "model_id": "FLUX.1-dev fp8", "license": "non-commercial" }
  }
}
```

**`prompt_version` moves when the assembly order or the wording template changes.**
**`pack_version` moves when any content changes, in any named style.** Both land on every row, so
any image names the exact recipe that produced it. One `pack_version` covers every style, so an
edit to one style does not need its own version field.

**The `curated` table ships empty.** The fixture day is Halifax, not Ponta Delgada, so a Ponta
Delgada override would name a subject the first slice does not hold. Kelby adds the first curated
prompt when he wants one.

**Every style is a postcard style.** `ARTWORK_OF` (**K5**) names the style key each subject type
uses, so the app varies its artwork across ports and occasions without losing coherence.

**Concept E is the style authority (Kelby, 2026-08-13).** The look is the travel journal that
shipped as `D:\projects\tripplanner\features\today\qml\TodayScreen.qml`, documented at
`D:\projects\tripplanner\client\docs\concepts\README.md:165`, with its colours in
`D:\projects\tripplanner\kit\SkinCatalogue.cpp`. The target is a postcard taped to
the top of the Today page: the render is the picture face, and QML draws the card border, the
tape and the stamp. `D:\projects\tripplanner\docs\brochure\` and
`D:\projects\tripplanner\docs\jill-review\` are earlier explorations that Concept E superseded;
do not derive style words from them. Kelby signs the pack off once, against the first render on
the real page, and every subject inherits its declared style from `ARTWORK_OF`.

### Providers and models

**(Kelby's ruling, was Q3.)** The stack is ComfyUI, headless, on dad2023, reached over Tailscale.
The job runner posts a saved ComfyUI graph to the `/prompt` endpoint, with the prompt text and the
seed injected into the graph's slots, then polls `/history` for the result. ComfyUI supplies the
job queue; the artwork worker's row lease (**K12**) still governs which PocketBase row is in flight.

| Provider | Model | Role |
|---|---|---|
| `sdxl-comfyui` (default) | An SDXL illustration checkpoint, plus one style LoRA per postcard style | Every postcard and every card. The RTX 4070 has 12 GB of VRAM. SDXL fits with room and renders in seconds. One LoRA per style is what makes several named styles cheap — the graph does not change. |
| `flux-comfyui` (alternate) | FLUX.1-dev at fp8 quantization | Hero images. It composes better and it fits 12 GB quantized, at the cost of a slower render. Its licence is non-commercial, which suits a family trip app but would block a public store release. `FLUX.1-schnell` (Apache-2.0) is the licence-clean alternative, recorded here for a future release. |

The provider interface stays the durable part (**K13**). The model is a configuration value, not a
design commitment: a new checkpoint, LoRA or graph is a pack or provider-config edit, never a
schema change.

**Host.** dad2023 tailnet `100.124.92.80`, ComfyUI port `8188`. Env `TP_COMFY_URL`: `http://127.0.0.1:8188` when the worker runs on dad2023; `http://100.124.92.80:8188` from another tailnet machine.

**This brief implements `sdxl-comfyui` only** (**Q4** default). The registry answers
`flux-comfyui` with a named error until Kelby rules that a hero image needs it.

### Job lifecycle

```mermaid
stateDiagram-v2
  [*] --> requested
  requested --> generating : worker leases
  generating --> review : provider returns bytes
  generating --> failed : provider error or lease expiry
  review --> approved : Kelby approves
  review --> rejected : Kelby rejects
  approved --> published : export bundle writes the file
  failed --> [*]
  rejected --> [*]
  published --> superseded : a newer row replaces it
```

| State | Written by | Meaning |
|---|---|---|
| `requested` | An editor, or a seed tool | The subject wants artwork. The prompt is already resolved and stored. |
| `generating` | The worker | The worker holds a lease until `lease_expires`. |
| `review` | The worker | The image file is attached. Nothing has shipped. |
| `approved` | Kelby, through the review command | Provenance is complete (**K14**). The image may ship. |
| `published` | The export tool | The file sits in the client bundle under its content-hash name. |
| `rejected` | Kelby | The image is wrong. The row keeps the reason. |
| `failed` | The worker | The provider failed. The row keeps the error and the attempt count. |
| `superseded` | The export tool | A newer approved row for the same subject and role took over. |

**Failure handling.** The worker writes `failed` with an error string and an attempt count. It does
not retry in place. A retry is a new `requested` row with `supersedes` set and `attempt` raised, so
`seedFor` returns a different seed and the provider does not repeat itself.

**Lease expiry.** A row in `generating` past `lease_expires` returns to `requested`. One worker runs
in v1, in the spirit of the single-writer seed rule (**Brief 05 K21**). The lease keeps a second
worker safe if Kelby ever starts one.

**Regeneration after rejection** takes one command:
`node host/tools/artwork-request.mjs --subject days:<id> --role postcard --retry`.

### Storage and delivery

**On the server.** The image is a `file` field on the `artworks` row, exactly like `documents` and
`memories` use today. PocketBase stores the original render. The row also stores the delivery
width, height, byte count and sha256.

**Render then deliver.** The provider renders at the role's `render` size. The export tool writes
the `deliver` size as WebP, at about 300 KB per image. **(Kelby's ruling, was Q7 and Q8.)** WebP
needs Qt's WebP image plugin. `D:\projects\tripplanner\client\CMakeLists.txt` links no image
plugin today, and a shared Qt 6.8 build loads both the JPEG and the WebP plugin from the Qt
install. The client test suite asserts that `QImageReader` reports `webp`, so a kit without the
plugin fails the gate before a device sees a blank frame.

**This slice compiles one trip's artwork into the app** as the 08 delivery path. Brief 06b
shipped runtime GET. Store/sync (bundle off QRC into app data) is TDD Phase 3. Escape is the
fixture trip, so `D:\projects\tripplanner\host\tools\export-artwork-bundle.mjs` writes its images
straight into `client\assets\artwork\`, and CMake compiles them into the QRC:

```
D:\projects\tripplanner\client\assets\artwork\
  artwork_manifest.json
  day4-halifax.<hash8>.webp
  occ-dinner.<hash8>.webp
```

Manifest shape:

```json
{
  "bundle_version": "2026.08.13.1",
  "style_version": "2026.08.1",
  "entries": {
    "day4-halifax": { "file": "day4-halifax.7f3a91c2.webp", "w": 1080, "h": 720, "sha256": "…" }
  }
}
```

The fixture day is day 4, Halifax, so the first key is `day4-halifax`. The file name
`escape_day6.json` predates the current fixture content and does not name the day.

`client\CMakeLists.txt` adds the directory to the QRC. The fixture names `artworkKey`.
`TodayViewModel::heroSource()` maps the key through the manifest to a `qrc:` path, and applies the
**K19** fallback when the key is absent. About 20 ports at about 300 KB each, as WebP, is about
8 MB for the Escape trip. That 8 MB describes this one trip, not the application binary.

**The product: artwork is per-trip content, not part of the binary (Kelby's ruling).** Kelby
carries several trips on one phone, and a second trip must not require a new app build. The phone
downloads a trip's images when the user adds the trip, or on wifi at plan time, and writes them to
the application data directory, never into the application binary. The application binary stays
one size no matter how many trips the phone carries. **Brief 06b shipped the runtime GET channel.**
Moving the bundle from QRC to app data, and a full store, is TDD Phase 3. The manifest shape does
not change, so the ViewModel does not change. **Brief 08 proves the manifest shape and the
`heroSource` contract the channel already uses.**

### Determinism and reproducibility

Every published row carries the full recipe:

| Field | Purpose |
|---|---|
| `prompt` and `negative` | The literal strings sent to the provider |
| `prompt_hash` | Detects a silent prompt change |
| `prompt_version` | The assembly template |
| `style_version` | The pack version |
| `provider_id` and `model_id` | Which backend and which weights |
| `seed` | The sampler seed from `seedFor` |
| `params_json` | Steps, sampler, guidance, size |
| `image_sha256` | The delivered bytes |

`node host/tools/artwork-reproduce.mjs --id <artwork_id>` rebuilds the prompt from the stored subject and
the stored versions, and asserts that the rebuilt `prompt_hash` matches the stored one. A mismatch
means the pack or the table moved under a published image, and the gate reports it. Pixel equality
is not asserted (**K15**).

### Cost

Both providers cost electricity, not a vendor invoice, because both run on dad2023. Measured
on 2026-08-14 against the live `sdxl-comfyui` graph (1536x1024, 28 steps, `dpmpp_2m` /
karras, journal-watercolour LoRA) on the RTX 4070: **22 seconds** for the first postcard of a
session, **16 seconds** for a warm new-seed render. Same seed after a cache hit is sub-second
and does not count. The Escape trip needs roughly 17 day postcards plus about 20 occasion
cards, so a warm drain is about ten minutes, not an evening. `flux-comfyui` is slower and is
reserved for hero images. The worker takes a `--max-images` flag and stops at the cap.
Worker success writes `approved` (Brief 06b K6); `--max-images` is the runaway guard.

### Licensing

The style pack records a `license` string per provider entry, and the gate requires it. Three rules
apply:

1. Use a local model whose weights permit the output use. This is a personal trip app, not a product.
2. Never use a photograph as an image input for postcard artwork. Text prompts only. This keeps the output clear of any specific photographer's frame.
3. Depict a place, never a brand. No cruise-line marks, no restaurant logos, no product packaging.
4. **`flux-comfyui`'s licence, `FLUX.1-dev`, is non-commercial.** That suits a family trip app but
   would block a public store release. `FLUX.1-schnell` (Apache-2.0) is the licence-clean
   alternative, recorded in the pack for a future release. **(Kelby's ruling, was Q3.)**

### Content safety

1. **No faces and no likeness.** The negative prompt blocks people. Postcards are places.
2. **No traveler photographs as inputs.** Visual try-on has its own privacy rules and its own brief.
3. **Only declared facts leave the server.** The `facts` list in `ARTWORK_OF` is the allow list.
4. **A human sees every image before it ships.** This is the real control (**K11**).
5. **Both providers run on dad2023.** Neither sends a fact to a third-party vendor.

### Failure and fallback on the Today page

| Case | What Today shows |
|---|---|
| Approved artwork for the day | The generated postcard under the tape |
| No artwork, `dayKind` known | The bundled generic plate for `port`, `sea`, `embark` or `disembark` |
| No artwork, nothing known | A flat plate in the skin's frame colour, behind the image, with the existing caption below it |
| Manifest entry present, file missing | The flat plate. The gate fails the build, so this never reaches a device |

The caption text is unchanged and stays inside the word budget. No new string enters the screen.
The caption sits on the polaroid frame, so the **K20** scrim belongs behind the passport stamp,
which is the one element over the photograph.

---

## API and interface changes

### Schema — migration `010_artworks.js`

`define("artworks", "T1", [ … ])`. Collection count 30 → 31. Migrations 8 → 9.

| Field | Type | Notes |
|---|---|---|
| `subject_collection` | text, max 64, required | Must be a key of `ARTWORK_OF` |
| `subject_id` | text, max 32, required | The subject row id |
| `subject_key` | text, max 160, required | Slug from `subjectKey()`; the curated-override key |
| `role` | text, max 32, required | Must be in the subject's `roles` |
| `status` | select, required | `requested`, `generating`, `review`, `approved`, `published`, `rejected`, `failed`, `superseded` |
| `prompt` | text, max 2000 | Resolved at request time |
| `negative` | text, max 1000 | |
| `prompt_override` | text, max 2000, optional | Kelby's hand-written prompt (**K8** level 1) |
| `prompt_source` | text, max 16 | `override`, `curated` or `derived` |
| `prompt_hash` | text, max 64 | |
| `prompt_version` | number | |
| `style_version` | text, max 32 | |
| `provider_id` | text, max 64 | |
| `model_id` | text, max 160 | |
| `seed` | number | |
| `params_json` | text, max 2000 | |
| `image` | file, maxSelect 1 | The render |
| `image_sha256` | text, max 64 | |
| `width`, `height` | number | Delivered size |
| `attempt` | number | |
| `supersedes` | text, max 32, optional | The artwork id this row replaces |
| `error` | text, max 500, optional | |
| `review_note` | text, max 500, optional | Rejection reason |
| `lease_expires` | date, optional | |

Down migration deletes the collection.

### Catalog and hooks

| File | Change |
|---|---|
| `host\pb_hooks\collection_rules.js` | `RULES` and `define()`. 002 and 010 require it. Rule strings unchanged. |
| `host\pb_hooks\catalog.js` | Add `ARTWORK_OF`. Add `artworks: "assertArtworkSubjectScope"` to `AFTER_WRITE`. Do **not** add `artworks` to `PARENT_OF` (**K4**). |
| `host\pb_hooks\scope_lib.js` | Add `assertArtworkSubjectScope`: the subject collection is a known key, the subject row exists, and `artwork.scope` equals `subject.scope`. |
| `host\pb_hooks\artwork_prompt_lib.js` | **New.** Pure. The table above. |
| `host\pb_hooks\artwork_style_pack.js` | **New.** Generated twin. Never hand-edited. |
| `host\pb_hooks\artwork.pb.js` | **New.** Thin. On create, resolve the prompt and stamp the versions. On update, call `nextStatusAllowed` and `provenanceComplete`, and freeze the provenance fields once `approved`. The hook holds no rule of its own. Loads the library inside the callback with ``require(`${__hooks}/artwork_prompt_lib.js`)``. |

### Tools

| File | Role |
|---|---|
| `host/tools/sync-artwork-styles.mjs` | **New.** JSON versus twin, `pack_version` plus content hash, `--write` regenerates. Modelled on `host/tools/sync-cash-defaults.mjs`. |
| `host/tools/artwork-request.mjs` | **New.** Create `requested` rows for a subject, a day range, or a whole trip. `--retry` supersedes a rejected row. |
| `host/tools/artwork-worker.mjs` | **New.** Runs on dad2023. Polls, leases, calls a provider, uploads, moves the row to `review`. |
| `host/tools/artwork-providers/index.mjs` | **New.** The provider registry. `getProvider(id)` returns a named error for an unknown id. |
| `host/tools/artwork-providers/sdxl-comfyui.mjs` | **New.** Default provider. Posts the SDXL graph plus style LoRA to ComfyUI's `/prompt` endpoint on dad2023, polls `/history`. |
| `host/tools/artwork-providers/flux-comfyui.mjs` | **Not built in this brief** (**Q4**). The registry names it and answers with "provider not built". |
| `host/tools/artwork-review.mjs` | **New.** List rows in `review`, open an image, approve or reject with a note. |
| `host/tools/export-artwork-bundle.mjs` | **New.** Writes approved images plus the manifest into `client/assets/artwork/`. Marks rows `published`. |
| `host/tools/artwork-reproduce.mjs` | **New.** Rebuilds a stored prompt and compares the hash. |

### Client changes

| File | Change |
|---|---|
| `client/fixtures/escape_day6.json` | Add `artworkKey` and `dayKind` on the day, and `artworkKey` on each occasion row. Keep the `design fixture - not sync` label. |
| `kit/TripData.h`, `client/TripDataParser.cpp` | Carry and read the two new keys. |
| `client/FixtureTrip.h/.cpp` | Add `artworkKey` and `dayKind`. Add `artworkKey` to the occasion row model role list. Load `artwork_manifest.json` from the QRC. A missing or bad manifest returns false and leaves the table empty. |
| `features/today/TodayViewModel.h/.cpp` | Add `Q_PROPERTY(QString heroSource …)`. It resolves the key through the manifest and applies the **K19** fallback. |
| `features/today/qml/JournalPhoto.qml` | Line 21 binds `source: Today.heroSource`. Add a flat plate behind the image for tier 3. Add the **K20** scrim behind the passport stamp. |
| `kit/SkinCatalogue.cpp` | Add a `scrim` token on all five skins, so the contrast gate can measure against it. |
| `client/CMakeLists.txt` | Add `assets/artwork/` and the generic plates to the QRC. The network `FATAL_ERROR` guard is untouched. Qt supplies the WebP plugin; a test asserts it. |

**No Qt Network module. No `http://`. No `:8091`. The client gate greps stay green.**

---

## Alternatives considered

| Alternative | Verdict |
|---|---|
| **A file field on every subject collection** | Reject. No lifecycle, no provenance, no review, and one migration per new subject type. |
| **Two collections: `artworks` plus `artwork_jobs`** | Reject for v1. The lifecycle fits in one `status` field, and a retry is already a new row. Add `artwork_jobs` later if job telemetry outgrows the row. |
| **A typed relation per subject type** | Reject. It is the per-type branch pile in schema form. |
| **Prompt built inside the hook** | Reject. The hook must stay thin, and a prompt inside a hook cannot be unit-tested. |
| **Style constants in code** | Reject. The twinned pack already gives versioning, a gate, and a place for curated overrides. |
| **Automatic publication with a safety classifier** | Reject. A classifier catches nudity, not a six-fingered hand or a wrong harbour. Kelby's eye is cheaper and better. |
| **Generation on SERVER-2019** | Reject. `docs\product-spec.md` §14.3. The P2000 cannot do the work. |
| **Generation on the phone** | Reject. No hardware, no network at sea, and it breaks the client no-network rule. |
| **The client downloads artwork at run time** | Reject for Brief 08. Shipped in Brief 06b `ArtworkChannel`. Remaining store/sync is TDD Phase 3. |
| **Stock photography instead of generation** | Reject. Licensing per port, no named postcard style, and no coverage of a sea day or an occasion. |
| **Text rendered inside the image** | Reject (**K9**). Diffusion text is unreliable and it escapes the word-budget gate. |
| **One artwork per skin** | Defer (**Q6**). Five renders per subject for a look the scrim already handles. |

---

## Test plan by seam

Every seam gets expected cases, edge cases, and error or boundary cases. New test files go into the
explicit `ArgumentList` in `D:\projects\tripplanner\tools\verify.ps1`. The gate does not glob.

### Seam 1 — pack JSON to JS twin (`host/tests/artwork/style_pack.test.js`)

| Case | Expect |
|---|---|
| Matching JSON and twin | `comparePacks` ok |
| `pack_version` drift | Nonzero exit, named issue |
| Content-hash drift | Nonzero exit, named issue |
| Missing twin | Fail with the file path |
| Provider entry without a `license` | Fail |
| Role missing `render` or `deliver` | Fail |

### Seam 2 — `ARTWORK_OF` table to schema (`host/tests/artwork/catalog.test.js`)

| Case | Expect |
|---|---|
| Every key names a real collection | Pass |
| Every `facts` entry names a real field on that collection | Pass |
| Every `roles` entry has a recipe in the style pack | Pass |
| An unknown role in the table | Fail with the role name |
| An empty `facts` list | Fail |

### Seam 3 — pure prompt library (`host/tests/artwork/prompt.test.js`)

| Case | Expect |
|---|---|
| Halifax port day, frozen context | An exact prompt string |
| Sea day with no `port_name` | A valid prompt, no empty fragment, no double comma |
| A field outside `facts` on the row | Absent from the prompt |
| `prompt_override` set | `source` is `override` |
| Curated key present, no override | `source` is `curated` |
| Neither present | `source` is `derived` |
| `subjectKey` with accents and spaces | ASCII slug, stable |
| `seedFor` same inputs twice | Same uint32 |
| `seedFor` with `attempt` raised | A different uint32 |
| `promptHash` key-order independence | Same hash |
| Unknown collection | `validateRequest` errors, no throw |
| Role not in `spec.roles` | `validateRequest` errors |
| `null` row, `undefined` row | Errors, no throw |
| Every legal status pair, then every illegal one | `nextStatusAllowed` true, then false |
| A row with one provenance field absent | `provenanceComplete` names it |
| `reproduceCheck` before and after a pack version move | Ok, then not ok with both hashes |

### Seam 4 — hook to PocketBase (`host/tests/artwork/integration_hooks.test.js`, `host/tests/artwork/integration_request.test.js`)

| Case | Expect |
|---|---|
| Create with a Scope A subject and Scope A scope | Stored |
| Create with a Scope A subject and Scope B scope | 400 |
| Create naming a subject id that does not exist | 400 |
| Create naming a collection outside `ARTWORK_OF` | 400 |
| Scope change after create | Rejected, including for the superuser |
| `requested` to `approved` in one write | 400, the review state cannot be skipped |
| Provenance incomplete on `approved` | 400 (**K14**) |
| Provenance edit after `approved` | 400 |
| A member who is not an editor creates a row | 403 |
| Scope C lists Scope A artwork | Allowed |
| An outsider lists any artwork | Empty |
| `artwork-request.mjs` creates one row, then refuses a duplicate | Stored, then refused |
| `artwork-request.mjs --retry` | A new row with `supersedes` and a raised `attempt` |
| `artwork-review.mjs --approve` on an incomplete row | Refused |

**Three tools need a seam, and this is it.** `artwork-request.mjs` and `artwork-review.mjs` drive
PocketBase, so their pure cores belong here. `artwork-reproduce.mjs` reduces to `reproduceCheck`,
which seam 3 covers. The 99% floor applies to every one of them.

### Seam 5 — worker to queue (`host/tests/artwork/worker_queue.test.js`, `host/tests/artwork/worker_lease.test.js`, `host/tests/artwork/worker_helpers.test.js`, fake provider)

| Case | Expect |
|---|---|
| One `requested` row | Leased, generated, moved to `review` |
| A lease already held and unexpired | Skipped |
| A lease expired | Reclaimed |
| The provider throws | `failed` with the error text, attempt raised |
| The provider times out | `failed`, the lease released |
| The provider returns zero bytes | `failed`, no file attached |
| The provider returns the wrong size | `failed`, size named |
| `--max-images 1` with three rows | Exactly one row processed |
| No rows | Clean exit zero |

### Seam 6 — provider interface (`host/tests/artwork/provider.test.js`)

| Case | Expect |
|---|---|
| The fake provider and `sdxl-comfyui` satisfy the same signature | Pass |
| An unknown `provider_id` | Named error, no throw |
| `getProvider("flux-comfyui")` | "provider not built" |
| A provider given a fact outside the allow list | Impossible by construction; asserted |

The three ComfyUI network wrappers hold no logic and the gate cannot reach a ComfyUI instance.
Their proof is the live run on dad2023. `buildGraph` and `parseHistory` are pure and covered.

### Seam 7 — export tool to client assets (`host/tests/artwork/export.test.js`)

| Case | Expect |
|---|---|
| One approved row | One file plus one manifest entry, matching sha256 |
| The file name carries the content hash | Pass |
| Two approved rows for one subject and role | The newer publishes, the older becomes `superseded` |
| A row in `review` | Not exported |
| A stale file with no manifest entry | Removed, and reported |
| A manifest entry with no file | Fail, nonzero exit |

### Seam 8 — fixture to ViewModel (`client/tests/`, `features/today/tests/`, CTest)

| Case | Expect |
|---|---|
| `artworkKey` present in the manifest | `heroSource` is the `qrc:` path |
| `artworkKey` absent, `dayKind` known | The generic plate for `dayKind` |
| `artworkKey` empty and `dayKind` unknown | An empty string; QML paints the flat plate |
| The manifest fails to parse | An empty string, no crash |
| `QImageReader` supported formats | The list holds `webp` |

### Seam 9 — ViewModel to QML (look-lock capture)

| Case | Expect |
|---|---|
| Today renders the postcard in the taped frame | Capture in `client\docs\look-lock\` |
| The passport stamp over the image | Contrast at or above 4.5:1 against the scrim |
| The `Image` source | Equal to `Today.heroSource` |
| Word count at rest | At or under 40 app words, unchanged |
| Every skin | Layout geometry unchanged (**Brief 06 K4**) |

---

## Gate changes

### `D:\projects\tripplanner\tools\verify.ps1`

1. Add a `host/tools/sync-artwork-styles.mjs` call beside the entry and cash sync calls.
2. Append these to the explicit `ArgumentList`:
   - `host/tests/artwork/style_pack.test.js`
   - `host/tests/artwork/catalog.test.js`
   - `host/tests/artwork/prompt.test.js`
   - `host/tests/artwork/integration_hooks.test.js`
   - `host/tests/artwork/integration_request.test.js`
   - `host/tests/artwork/worker_queue.test.js`
   - `host/tests/artwork/worker_lease.test.js`
   - `host/tests/artwork/worker_helpers.test.js`
   - `host/tests/artwork/convert.test.js`
   - `host/tests/artwork/provider.test.js`
   - `host/tests/artwork/export.test.js`
3. Collection count moves 30 → 31. Migration count moves 8 → 9.
4. The open-API-rule audit covers `artworks` with no change; it comes from the `RULES` map.
5. The file stays ASCII only.

### `D:\projects\tripplanner\tools\verify-ui.ps1`

1. Keep every no-network grep exactly as it is. The worker and the tools live outside `client\`.
2. Add a manifest check: every `artworkKey` in the fixture resolves to a manifest entry, every entry names a file that exists, and every sha256 matches.
3. Add an orphan check: `client\assets\artwork\` holds no file the manifest does not name.
4. Extend `contrast_check.py` to measure the passport stamp against the scrim colour.
5. Keep `word_budget_check.py` unchanged. Artwork adds no string.

---

## Staged delivery plan

### Stage 1 — one real postcard, no server change

| | |
|---|---|
| **Title** | Add the artwork style pack, the pure prompt library, and one Halifax postcard |
| **Files** | `kit/data/artwork_styles/packs/2026.08.1.json`, `host/pb_hooks/artwork_style_pack.js`, `host/pb_hooks/artwork_prompt_lib.js`, `host/tools/sync-artwork-styles.mjs`, `host/tests/artwork/style_pack.test.js`, `host/tests/artwork/prompt.test.js`, `tools/verify.ps1`, `client/assets/artwork/`, `client/fixtures/escape_day6.json`, `features/today/TodayViewModel.*`, `client/FixtureTrip.*`, `kit/TripData.h`, `client/TripDataParser.cpp`, `kit/SkinCatalogue.*`, `features/today/qml/JournalPhoto.qml`, `client/CMakeLists.txt` |
| **Not in this stage** | The collection, the hook, the worker, the review command |
| **Description** | Kelby runs one generation by hand on dad2023 with a prompt the library produced. The image lands in the bundle. Today shows Halifax. Both gates stay green. Migrations stay 8/8 and collections stay 30/30. |

This is the smallest slice that puts a real postcard on the Today page. It proves the style contract
and the delivery path before any schema moves.

### Stage 2 — the collection and the lifecycle

`host\pb_hooks\collection_rules.js`, migration `010_artworks.js`, `artwork.pb.js`,
`assertArtworkSubjectScope`, `ARTWORK_OF` for `days`, `host/tools/artwork-request.mjs`,
`host/tools/artwork-review.mjs`, `host/tools/export-artwork-bundle.mjs`, `host/tools/artwork-reproduce.mjs`, and
seams 2, 4 and 7. Collections 31/31. Migrations 9/9.

### Stage 3 — the worker and the providers

`host/tools/artwork-worker.mjs`, the provider registry, `sdxl-comfyui`, the lease, and seams 5 and 6.
Runs on dad2023. `flux-comfyui` stays unbuilt (**Q4**).

### Stage 4 — generalise and batch

Add `occasions` and `places` to `ARTWORK_OF`. Generate the full Escape set. Review it in one sitting.
Export one bundle.

### Stage 5 — store delivery (load-bearing; TDD Phase 3, not remaining 06b)

The 06b channel already GETs live art. Stage 5 moves the bundle from QRC to app data so
`heroSource` can return a `file://` path after a trip download. The manifest shape does not
change. **This stage is not optional in the product** (**Kelby's ruling, was Q8**): a phone
that carries several trips must download each trip's artwork on demand, not compile it into
one growing binary. That store path is TDD Phase 3.

---

## Security and privacy considerations

| Concern | Severity | Mitigation |
|---|---|---|
| A private subject's facts reach a third-party vendor | Low | Both providers run on dad2023 over Tailscale (**K13**); the `facts` allow list (**K5**) still limits what any provider reads |
| Artwork on a private subject leaks to Scope A | **High** | `assertArtworkSubjectScope` requires equal scope (**K4**) |
| A traveler's likeness appears in artwork | **High** | No photograph input, and the negative prompt blocks people |
| A bad image reaches the phone | Medium | Manual approval (**K11**) and the export gate |
| Provenance edited after approval | Medium | The hook freezes the provenance fields at `approved` |
| A stale file ships under a reused name | Low | Content-hash file names (**K18**) |
| Worker credentials on dad2023 | Medium | A dedicated service user with editor rights only, over Tailscale, in the existing secrets path |
| Model licence drift | Low | The pack requires a `license` string per provider, and the gate checks it |

---

## Observability

| Signal | Where |
|---|---|
| Pack drift | `host/tools/sync-artwork-styles.mjs` PASS or FAIL line in the server gate |
| Queue state | `host/tools/artwork-review.mjs --summary` prints a count per status |
| Worker run | One line per row: id, subject key, provider, seconds, result |
| Bundle | The export tool prints published, superseded, and removed counts |
| Coverage | The server gate coverage row, at or above 99 lines and 95 branches |
| Client | The manifest check and the contrast check in `tools/verify-ui.ps1` |

---

## Open questions for Kelby

| # | Question | Default if Kelby says nothing |
|---|---|---|
| **Q1** | **Numbering.** `design-brief-06-ui-appearance.md` reserves Brief 07 for the packing recommender. Is artwork Brief 07, and packing Brief 08? Or is artwork Brief 08? | **Decided.** Artwork is Brief 08. Brief 07 stays reserved for the packing recommender. |
| **Q2** | **House style.** Is a mid-century travel-poster gouache the right look beside Jill's mockups, or should the postcard read as a photograph? | **Decided, then refined.** Postcard-like art, never a photograph, in several named styles selected per subject by key. Kelby chose **Concept E** on 2026-08-13, so all four styles are journal-native: `journal-watercolour`, `journal-ink-wash`, `journal-gouache`, `journal-linocut`. The render is the picture face only — the card border, the tape and the stamp are QML. |
| **Q3** | **Local backend.** Which diffusion backend runs on dad2023, and at which endpoint? Which model and which weights? | **Decided.** ComfyUI, headless, on dad2023, over Tailscale. Default `sdxl-comfyui`: an SDXL illustration checkpoint plus one style LoRA per postcard style. Alternate `flux-comfyui`: FLUX.1-dev at fp8 for hero images, with FLUX.1-schnell recorded as the licence-clean substitute. |
| **Q4** | **Alternate provider staging.** Ship `flux-comfyui` in Stage 3, or leave it as an interface with no implementation until `sdxl-comfyui` proves insufficient for a hero image? | Ship the interface. Leave the implementation until it is needed. |
| **Q5** | **Coverage.** Which subjects get artwork before the ship sails: 17 days only, or days plus about 20 occasions? | Days first. Occasions follow in Stage 4, and Stage 4 starts when Stage 3 passes. |
| **Q6** | **Per-skin variants.** One image behind a scrim in all five skins, or a paper variant and a dark variant per subject? | One image plus the scrim. Two variants doubles the render cost and the review time. |
| **Q7** | **Delivery format.** JPEG for certainty, or WebP for size, at the cost of a Qt image-format plugin on Android? | **Decided.** WebP. Qt supplies the WebP image plugin, and a client test asserts that `QImageReader` reports the format. |
| **Q8** | **Bundle size budget.** Roughly 40 images at 1080x720 JPEG is near 8 MB in the APK. Is that acceptable, or should Stage 5 land before the trip so the bundle downloads instead? | **Decided.** WebP at about 300 KB per image; about 20 ports is about 8 MB. That figure describes one trip, not the application binary. In this fixture slice the Escape trip compiles into the app, because the client cannot fetch (Brief 06). In the product, artwork is per-trip content that downloads to app data on adding a trip or on wifi at plan time, so the binary stays one size regardless of trip count. Stage 5 (sync delivery) is load-bearing for the product on this ground, not optional. |
| **Q9** | **Approval surface.** A command-line review that opens each file, or a small QML review page on the desktop build? | Command line. It is one evening of work either way, and the command line ships sooner. |
| **Q10** | **Occasion image reuse.** The fixture currently points three occasions at one plate. Should Stage 4 give every occasion its own image, or should occasion `kind` share one image per kind? | One image per `kind`. It cuts the render count by about half and no user notices. |
| **Q11** | **Retention after a trip ends.** When a trip is over, what does the phone keep? **Undecided — Kelby has not ruled.** Recommendation: a finished trip drops its full-size images and keeps one small postcard per port, about 600 px and roughly 60 KB; twenty ports is about 1.2 MB. The server keeps every original. If the user opens a past trip and wants full size, the phone re-fetches on wifi. Nothing deletes while the trip runs, and nothing deletes the server copy. This caps the phone at one trip of full artwork plus a small tail per past trip. This needs a new seam: a trip-ended state the client can read, and a prune step that runs on it. | No pruning. The phone keeps every downloaded image for every trip until Kelby rules. |

No open question remains. Stage 1 used the defaults above.

---

## References

| Path | Why |
|---|---|
| `D:\projects\tripplanner\CLAUDE.md` | Working agreements: TDD, coverage floor, gates, PowerShell wrapper |
| `D:\projects\tripplanner\docs\product-spec.md` §7.5, §8, §14.3, §14.4 | Generation on dad2023; the P2000 ruling; the media and hero-image model |
| `D:\projects\tripplanner\docs\design-brief-06-ui-appearance.md` | K7 layering, K20 no-network, the skin set, the word budget |
| `D:\projects\tripplanner\docs\design-brief-05-trip-day-occasion.md` | K4 non-parent scope path, K21 single-writer seed, pure-library culture |
| `D:\projects\tripplanner\docs\access-control-contract.md` | T1–T5 templates; who reads and writes each row |
| `D:\projects\tripplanner\host\pb_migrations\002_collections.js` | The `define()` factory and the `RULES` map |
| `D:\projects\tripplanner\host\pb_hooks\catalog.js` | `PARENT_OF` and `AFTER_WRITE`, the model for `ARTWORK_OF` |
| `D:\projects\tripplanner\host\tools\sync-cash-defaults.mjs` | The pack-twin gate this brief copies |
| `D:\projects\tripplanner\features\today\qml\JournalPhoto.qml` line 21 | The static hero this brief replaces |
| `D:\projects\tripplanner\features\today\TodayViewModel.h` | Where `heroSource` lands |
| `D:\projects\tripplanner\client\fixtures\escape_day6.json` | Where `artworkKey` and `dayKind` land |
| `D:\projects\tripplanner\tools\verify.ps1` | Server gate; explicit test list, not a glob |
| `D:\projects\tripplanner\tools\verify-ui.ps1` | Client gate; the no-network greps |

---

## Revision summary

| Rev | Date | Change |
|---|---|---|
| 0 | 2026-08-13 | Initial draft — subject abstraction, style pack, job lifecycle, bundle delivery, five stages |
| 1 | 2026-08-13 | Work-order review found gaps in rev 0. No **K** number changed. Corrections listed below. |
| 2 | 2026-08-14 | Cost: timed live `sdxl-comfyui` on dad2023. 22s first / 16s warm per 1536x1024 postcard. Replaced "a small number of minutes" and "one evening of batch work". Worker success is `approved` (06b K6). |

Rev 1 corrections:

- The hero moved to `D:\projects\tripplanner\features\today\qml\JournalPhoto.qml` line 21. Rev 0 named `TodayScreen.qml` line 110, which commit `1fba0d8` retired.
- **K20** names the passport stamp, not the caption. The caption sits on the polaroid frame below the image.
- The fixture day is day 4, Halifax. The first artwork key is `day4-halifax`, not `day6-halifax`.
- The fixture gains `dayKind`. **K19** tier 2 had nothing to select on.
- **K3** records that `define()` and `RULES` live in `collection_rules.js` so packing 009 and artwork 010 can both require them.
- The prompt assembly template is fixed in this brief; `prompt_version` names it.
- `nextStatusAllowed` and `provenanceComplete` join the pure library. The hook holds no rule.
- Seams now cover `artwork-request.mjs`, `artwork-review.mjs` and `artwork-reproduce.mjs`.
- Qt supplies the WebP plugin. `D:\projects\tripplanner\client\CMakeLists.txt` links no image plugin, so a client test asserts the format instead.
- Occasion artwork does not exist in the client. The plates sit on disk, and no fixture row names one.
- The style pack ships an empty `curated` table. The Ponta Delgada example named a subject the first slice does not hold.
- **K13** and the tools table record that only `sdxl-comfyui` is implemented, per the **Q4** default. Rev 0 said two implementations ship, which contradicted **Q4**.
- The architecture diagram no longer labels `flux-comfyui` as hosted. Both providers run on dad2023.

---

*End of Design Brief 08.*
