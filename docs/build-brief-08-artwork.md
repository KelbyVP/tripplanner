# Build Brief 08 — Generated Artwork (Subject, Prompt, Worker, Bundle)

**For:** the assistant writing the code  
**Status:** ready to build  
**Owner:** Kelby (`kelbyvp@gmail.com`)  
**Written:** 2026-08-13  
**Depends on:** Briefs 01–05 shipped on production `:8091`. Brief 06 client shell exists and is fixture-only.  
**Design:** `D:\projects\tripplanner\docs\design-brief-08-artwork.md` (authoritative for locked decisions **Brief 08 K1–K20**)

This is a work order. Everything you need is here or named here. Where this brief and the
design disagree, the **design wins**.

**Key Decision numbering:** every **K\*** below is a **Brief 08** decision. Cross-brief
references always use the full form, for example **Brief 05 K4** or **Brief 06 K20**. Do not
renumber.

**Read `D:\projects\tripplanner\CLAUDE.md` first.** Its rules govern this brief: test first,
99% line coverage and 95% branch coverage, one explicit test list in the gate, schema through
the `define()` factory, pure libraries split from wired hooks, and every shell command through
`powershell.exe -NoProfile -ExecutionPolicy Bypass`.

---

## 1. What you are building

A subsystem that renders a tailored image for a named subject, records how it was made, waits
for Kelby to approve it, and writes it into a bundle the Qt client already holds.

```
ARTWORK_OF table      declares which rows may have artwork, and what the prompt may read
artwork_style_pack    curated postcard styles, twinned JSON -> JS, gated
artwork_prompt_lib    pure: facts -> prompt, hash, seed, transition rules
artworks collection   one row per image, one status field, full provenance
artwork worker        runs on dad2023, leases a row, calls ComfyUI, returns bytes
command-line tools    request, review, export, reproduce
client bundle         client/assets/artwork + artwork_manifest.json -> Today.heroSource
```

**Scope of this brief:**

1. One new collection, `artworks`, through migration `010_artworks.js`.
2. One curated style pack with several named postcard styles.
3. One pure prompt library.
4. One worker with a pluggable provider, and one provider implementation on dad2023.
5. Four command-line tools: request, review, export, reproduce.
6. One client change: an artwork key in the fixture, a `heroSource` property, a QML binding,
   and a three-tier fallback.
7. Test coverage of every seam, at 99% lines and 95% branches on the server side, and 99%
   lines on the client side.

**The network boundary is the export step.** Everything before `export-artwork-bundle.mjs` may
use the network. Nothing after it may. The Qt client reads files that a build already placed on
disk. The client never generates and never downloads.

---

## 2. Why this is next, and what it must reach

**Norwegian Escape sails 2026-09-26.**

`D:\projects\tripplanner\client\qml\components\JournalPhoto.qml` line 21 loads
`qrc:/qt/qml/TripPlanner/assets/hero-sea.jpg` for every day of the trip. Halifax, Ponta Delgada
and a mid-Atlantic sea day all get the same picture. The page promises a postcard and delivers
wallpaper. Nobody can say which prompt produced any asset, so nobody can regenerate one. There
is no review step and no delivery path.

This slice must ship:

1. A real Halifax postcard on the Today page, from a prompt the library produced.
2. Full provenance on every published image, so any image regenerates from the record.
3. A human approval step before any image ships.
4. A manifest contract that Brief 06b's downloader can satisfy without a ViewModel change.
5. Both gates green.

---

## 3. State as of this brief — verified 2026-08-13

| Item | State |
|---|---|
| Server gate | `PASS migrations 8/8 collections 30/30 ruled` **today**. Brief 07 lands `009_packing_plans.js` first and moves the baseline to 9/9 and 31/31. See §3.1 |
| Migrations | `001`–`008` in `D:\projects\tripplanner\pb\pb_migrations\`. **`009` belongs to Brief 07 packing.** Artwork is `010` |
| `define()` factory | Local to the `migrate()` closure in `D:\projects\tripplanner\pb\pb_migrations\002_collections.js`. Migration 010 cannot reach it, and it does not try. See §6.1 |
| Catalog | `D:\projects\tripplanner\pb\pb_hooks\catalog.js` exports `PARENT_OF` and `AFTER_WRITE` only |
| `scope_lib.js` | Holds `AFTER_WRITE_IMPL`, four checks, and `resolveAfterWriteCheck` |
| Pack twin pattern | `D:\projects\tripplanner\tools\sync-cash-defaults.mjs` — copy this file's shape |
| Server tests | `D:\projects\tripplanner\tests\` — access, cash, entry, reminders, timeline. No `artwork` directory |
| Client hero | `D:\projects\tripplanner\client\qml\components\JournalPhoto.qml` line 21, hard-coded |
| Client caption | `Today.postcardCaption` sits on the polaroid frame, **below** the image, not over it |
| Client stamp | The passport stamp text sits **over** the image. This is the only text on the photograph |
| Client fixture | `D:\projects\tripplanner\client\fixtures\escape_day6.json` — Day 4, Halifax, Canada. No `artworkKey`, no day kind |
| Client tests | `D:\projects\tripplanner\client\tests\` — CTest, four binaries, OpenCppCoverage |
| Client QRC | `assets/hero-sea.jpg` plus icons and fonts, in `D:\projects\tripplanner\client\CMakeLists.txt` |
| Generation host | dad2023, RTX 4070, ComfyUI headless, over Tailscale. SERVER-2019 never renders |

### 3.1 Coordination with Brief 07 packing

Brief 07 (`D:\projects\tripplanner\docs\build-brief-07-packing-recommender.md`) is ahead of this
one in the queue and touches three of the same files. Read it before you start.

| Shared thing | Brief 07 takes | Brief 08 takes |
|---|---|---|
| Migration number | `009_packing_plans.js` | `010_artworks.js` |
| Collection count | 30 → **31** | 31 → **32** |
| Migration count | 8 → **9** | 9 → **10** |
| `tools/verify.ps1` twin step | `sync-packing-climate.mjs`, after the cash call | `sync-artwork-styles.mjs`, after the packing call |
| `tools/verify.ps1` test list | seven packing paths | seven artwork paths, appended after them |
| `tools/verify.ps1` synopsis | Briefs 01–07 | Briefs 01–08 |
| `catalog.js` `AFTER_WRITE` | `packing_plans: "assertPackingPlanRefsExist"` | `artworks: "assertArtworkSubjectScope"` |
| `docs/access-control-contract.md` | adds `packing_plans` T1 | adds `artworks` T1 |

**If Brief 07 has not landed when you start,** every gate line in this brief drops by one:
migrations `9/9` not `10/10`, collections `31/31` not `32/32`, and this migration becomes `009`.
State which case you are in, in the first commit message. Do not guess at gate output — run the
gate and read it.

The `AFTER_WRITE` map holds **one** check function name per collection
(`pb/pb_hooks/catalog.js:27`, `pb/pb_hooks/scope_lib.js:359`). Two names for one collection do not
work. `artworks` gets exactly one.

---

## 4. Locked product rules (do not "improve")

1. **Test first, always.** Write the failing test. Run it. See it fail. Then write the code.
   A test written after the code is not TDD, and this brief will not accept it.
2. **One new collection.** Collection count goes 31 → 32. Migration count goes 9 → 10. Both
   figures assume Brief 07 landed first (§3.1).
3. **Copy the rule strings from `002`, character for character, and pin them with a test.**
   Migration 003 already does this for `push_tokens` and `notice_log`
   (`pb/pb_migrations/003_reminders.js:88`). Follow 003. **Do not extract `define()` into a hook
   module** — no migration in the tree requires anything, `__hooks` binding inside the migrations
   VM is unproven, and a `migrate` run without `--hooksDir` would break `002`, which is already
   applied on production. See §6.1.
4. **`artworks` is not in `PARENT_OF`.** The client supplies `scope`. `assertArtworkSubjectScope`
   in `AFTER_WRITE` requires equal scope (**K4**).
5. **`ARTWORK_OF` is the only place a subject type is declared** (**K5**). A new subject type is
   a table entry plus a style key. Never a new branch and never a new collection.
6. **The `facts` list is an allow list.** A field the table does not name never reaches a
   provider. This is a privacy control (**K5**).
7. **Prompt derivation is pure** (**K7**). No database, no clock, no network, no randomness.
   The caller resolves the context and passes it in.
8. **Prompt precedence, highest first:** `prompt_override`, curated prompt, derived prompt
   (**K8**). The row records which level won.
9. **No words inside an image** (**K9**). The negative prompt blocks text, signs, captions
   and logos. Every caption is QML text.
10. **A human approves every image** (**K11**). There is no automatic path from `review` to
    `approved`.
11. **The worker runs on dad2023, never on SERVER-2019** (**K12**).
12. **Provenance is mandatory on publication** (**K14**). Eight fields. A row without all eight
    cannot reach `approved`.
13. **File names carry a content hash:** `<key>.<hash8>.webp` (**K18**).
14. **Three-tier fallback on Today** (**K19**). Never a broken image and never a stretched image.
15. **No Qt Network module, no `http://`, no `:8091` under `D:\projects\tripplanner\client\`.**
    The worker and the tools live outside `client\`, so the client greps stay green.
16. **`D:\projects\tripplanner\tools\verify.ps1` is ASCII only** and keeps an explicit test list.
    Never switch it to a glob.
17. **Do not design a prune step.** Retention after a trip ends is unruled (**Q11**). See §17.
18. **Do not build the downloader.** Sync delivery is Brief 06b. Brief 08 proves the manifest
    shape and the `heroSource` contract only.

---

## 5. The model (short)

```
subject row (days | occasions)
   -> ARTWORK_OF[collection]        declares roles, facts, subjectKey, style
   -> artwork_prompt_lib            facts -> prompt, negative, hash, seed
   -> artworks row                  status: requested -> generating -> review -> approved -> published
   -> artwork worker on dad2023     lease -> provider -> bytes -> review
   -> artwork-review.mjs            Kelby approves or rejects
   -> export-artwork-bundle.mjs     WebP + manifest into client/assets/artwork
   -> FixtureTrip                   reads artworkKey and the manifest
   -> TodayViewModel.heroSource     key -> qrc: path, or the fallback
   -> JournalPhoto.qml              binds source: Today.heroSource
```

### Lifecycle

| State | Written by | Meaning |
|---|---|---|
| `requested` | An editor, or `artwork-request.mjs` | The subject wants artwork. The prompt is resolved and stored |
| `generating` | The worker | The worker holds a lease until `lease_expires` |
| `review` | The worker | The image file is attached. Nothing has shipped |
| `approved` | Kelby, through `artwork-review.mjs` | Provenance is complete. The image may ship |
| `published` | `export-artwork-bundle.mjs` | The file sits in the bundle under its content-hash name |
| `rejected` | Kelby | The image is wrong. The row keeps the reason |
| `failed` | The worker | The provider failed. The row keeps the error and the attempt count |
| `superseded` | `export-artwork-bundle.mjs` | A newer approved row for the same subject and role took over |

Legal transitions, and no others:

```
requested  -> generating | failed
generating -> review | failed | requested   (the last one only on lease expiry)
review     -> approved | rejected
approved   -> published
published  -> superseded
failed     -> (terminal)
rejected   -> (terminal)
superseded -> (terminal)
```

A retry is a **new row** with `supersedes` set and `attempt` raised (**K10**). The worker never
retries in place.

---

## 6. The schema — migration `010_artworks.js`

### 6.1 Follow migration 003; do not extract the factory

`define()` and `RULES` live inside the `migrate()` closure of
`D:\projects\tripplanner\pb\pb_migrations\002_collections.js`. Migration 010 cannot reach them.

An earlier draft of this brief extracted both into `pb/pb_hooks/rule_templates.js` and had `002`
require it. **That plan is withdrawn.** Three facts kill it:

- No migration in `D:\projects\tripplanner\pb\pb_migrations\` contains a single `require(` or
  `__hooks` reference. Every `${__hooks}` require in the repo lives in `pb/pb_hooks/*.pb.js`.
- Whether `__hooks` is even bound inside the migrations VM is unverified.
- `002` is **already applied on production `:8091`**. A `migrate` run without `--hooksDir` would
  then fail on a migration that used to work. The blast radius is the whole schema.

**Do what migration 003 does.** `003_reminders.js:88` declares the T4 rule strings inline and
builds `push_tokens` and `notice_log` with `new Collection({…})`. Migration 010 declares the five
T1 strings inline the same way, and `tests\artwork\catalog.test.js` pins that the strings on the
live `artworks` collection equal the strings on the live `days` collection, character for
character (§14, Seam 2). The test is the guard against drift, not a shared module.

Brief 07 makes the same call for `009_packing_plans.js`
(`D:\projects\tripplanner\docs\build-brief-07-packing-recommender.md:221`), so both new
collections follow one pattern.

If you believe the extraction is still right, that is a schema-wide change on a live instance.
Ask Kelby; do not do it inside this brief.

### 6.2 The collection

`new Collection({ type: "base", name: "artworks", …T1 rules, fields: [ … ] })`, in the shape of
`pb/pb_migrations/003_reminders.js:99`. Prepend the two T1 base fields by hand, exactly as `002`
builds them: `scope` (relation to `scopes`, `maxSelect` 1, required) and `created_by` (relation to
`users`, `maxSelect` 1, required).

T1 is exactly these five rules. Copy them character for character:

| Rule | Value |
|---|---|
| `listRule` | `@request.auth.id != "" && scope.members.id ?= @request.auth.id` |
| `viewRule` | `@request.auth.id != "" && scope.members.id ?= @request.auth.id` |
| `createRule` | `@request.auth.id != "" && scope.editors.id ?= @request.auth.id` |
| `updateRule` | `@request.auth.id != "" && scope.editors.id ?= @request.auth.id` |
| `deleteRule` | `@request.auth.id != "" && scope.editors.id ?= @request.auth.id` |

Fields, in this order:

| Field | Type | Required | Constraint |
|---|---|---|---|
| `subject_collection` | text | yes | max 64. A key of `ARTWORK_OF` |
| `subject_id` | text | yes | max 32. The subject row id |
| `subject_key` | text | yes | max 160. The slug from `subjectKey()` |
| `role` | text | yes | max 32. A member of the subject's `roles` |
| `status` | select | yes | maxSelect 1. Values: `requested`, `generating`, `review`, `approved`, `published`, `rejected`, `failed`, `superseded` |
| `prompt` | text | no | max 2000 |
| `negative` | text | no | max 1000 |
| `prompt_override` | text | no | max 2000 |
| `prompt_source` | text | no | max 16. `override`, `curated` or `derived` |
| `prompt_hash` | text | no | max 64 |
| `prompt_version` | number | no | |
| `style_version` | text | no | max 32 |
| `provider_id` | text | no | max 64 |
| `model_id` | text | no | max 160 |
| `seed` | number | no | |
| `params_json` | text | no | max 2000 |
| `image` | file | no | maxSelect 1, maxSize 20971520, protected true, mimeTypes `image/png`, `image/webp`, `image/jpeg` |
| `image_sha256` | text | no | max 64 |
| `width` | number | no | |
| `height` | number | no | |
| `attempt` | number | no | |
| `supersedes` | text | no | max 32 |
| `error` | text | no | max 500 |
| `review_note` | text | no | max 500 |
| `lease_expires` | date | no | |

The down migration deletes the `artworks` collection and nothing else.

---

## 7. The catalog table — `ARTWORK_OF`

`D:\projects\tripplanner\pb\pb_hooks\catalog.js` gains one export beside `PARENT_OF` and
`AFTER_WRITE`. Do **not** add `artworks` to `PARENT_OF`.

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

**`places` is not an artwork subject. Decided, not deferred.** `places` is defined **T5 with
`{ scoped: false }`** (`pb/pb_migrations/002_collections.js:199`), so a `places` row carries **no
`scope` field at all**. `assertArtworkSubjectScope` compares `artwork.scope` to `subject.scope`;
against a `places` row that comparison has nothing to read. Brief 05 K20 also holds T5 `places`
out of the offline set.

The alternatives both cost more than they return. An unscoped-subject branch would put a hole in
the one check that keeps artwork inside its scope. Making `places` scoped is a schema change to a
collection that is already live on production, for no user-visible gain: `places` is reference
data, and **every port a traveler actually sees arrives through a `days` row**, which is scoped
and already in the table. A Halifax postcard hangs off the Halifax day, not off the Halifax place.

So `ARTWORK_OF` holds `days` and `occasions`, and the Seam 2 test fails any key whose collection
has no `scope` field. Revisit only if a screen ever renders a place that no day visits.

`occasions` uses `subjectKey: ["kind"]` on purpose: one image serves every occasion of a kind
(§17, Q10). The key collapse lives **in the table**, never in `artwork-request.mjs`.

| Key | Meaning |
|---|---|
| `roles` | The artwork kinds this subject may request. A role selects a size recipe from the pack |
| `facts` | The subject fields the prompt may read, in prompt order. Nothing outside this list reaches a prompt |
| `subjectKey` | The fields that build a stable curated-override key |
| `style` | The style key from the pack's `styles` table |

Aspect lives on the pack role (`pack.roles[role].aspect`), not on `ARTWORK_OF`. The catalog stays the single declaration of subject types. Add the `occasions` entry when Stage 4 starts.

`AFTER_WRITE` gains one line:

```js
artworks: "assertArtworkSubjectScope",
```

**Stage 2 ships the `days` entry only.** Stage 4 adds `occasions`.

**Duplicate requests.** Nothing in the database stops a second `requested` row for one
`(subject_key, role)`. Add a partial unique index in migration 010, in the shape of
`pb/pb_migrations/006_unique_concern_key.js:70`:

```
CREATE UNIQUE INDEX idx_artworks_live ON artworks (subject_key, role)
  WHERE status IN ('requested','generating','review','approved')
```

Terminal rows (`rejected`, `failed`, `superseded`) may repeat, so a retry history is legal.
`artwork-request.mjs` still checks first and prints a clear message; the index is what makes the
refusal true under a race.

---

## 8. The style pack

Source of truth: `D:\projects\tripplanner\data\artwork_styles\packs\2026.08.1.json`.  
Twin: `D:\projects\tripplanner\pb\pb_hooks\artwork_style_pack.js`. Generated, never hand-edited.  
Gate: `D:\projects\tripplanner\tools\sync-artwork-styles.mjs`.

**The pack targets Concept E** (Kelby's choice, 2026-08-13). Concept E is the travel-journal
look that shipped as the Today screen: kraft paper, a photograph taped at two corners, a rubber
passport stamp, a red margin rule. It is documented, with measured contrast ratios, at
`D:\projects\tripplanner\client\docs\concepts\README.md:165`.

Every generated image is a picture **taped into that journal**. Three consequences bind the pack:

1. **The palette words come from Concept E's tokens** — kraft `#E8DCC6`, card `#F2E9D6`, ink
   `#2B2A26`, muted `#5A5347`, red `#A3301E`, navy `#1F3A5F`. Prompts name them in words, not
   hex, because a diffusion model reads words.
2. **The generated file is the postcard's picture face, and nothing else.** A postcard taped to
   the top of Today is the target look, and `JournalPhoto.qml` already draws every part of that
   except the picture: the white card border, the two tape strips at the corners, the tilt, and
   the passport stamp. The render supplies the artwork inside the card. It paints no frame, no
   white border, no deckled or torn edge, no tape and no drop shadow — those arrive as QML, and
   a render that includes them lands a card inside a card. `fillMode: Image.PreserveAspectCrop`
   holds the aspect, so the picture must survive a small crop on the long edge: keep the subject
   off the extreme edges.
3. **Nothing saturated.** A flat bold poster gouache fights kraft paper. The four styles below
   are all paper-and-ink media that sit down on it.
4. **Leave the stamp somewhere to land.** The passport stamp sits over the picture
   (`JournalPhoto.qml:64`), and its own comment says it lands "over the pale sky". Every
   `composition` string therefore asks for generous sky or a plain ground. A busy corner under
   the stamp is what forces the scrim to work hard; a quiet one lets it stay light.

K6 still holds: several named styles, keyed by name, not one house style. They are now four
journal-native styles instead of four unrelated print traditions.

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
    "sdxl-comfyui": {
      "model_id": "sdxl-illustration-checkpoint + style LoRA",
      "license": "CreativeML-OpenRAIL-M"
    }
  }
}
```

`prompt_version` moves when the assembly order or the wording template changes. `pack_version`
moves when any content changes, in any named style. Both land on every row.

**Concept E is the style authority. There is no other.**
`D:\projects\tripplanner\client\docs\concepts\README.md:165` and the shipped
`D:\projects\tripplanner\client\qml\screens\TodayScreen.qml` define the look, and the tokens in
`D:\projects\tripplanner\client\src\theme\SkinCatalogue.cpp` define the colours.
`D:\projects\tripplanner\docs\brochure\` and `D:\projects\tripplanner\docs\jill-review\` are
earlier explorations that Concept E superseded — do not derive style words from them.

**How Kelby approves the pack.** Never by reading the JSON. Words on a page do not predict what
the model returns, so do not ask him to approve them. Stage 1, item 1.4 renders **three** Halifax
candidates, puts each one on the real Today page under the tape, captures the page, and shows him
the three captures side by side. He points at one. That is the approval, and it is the only one
this brief needs. If none of the three look right, change the style words and render three more —
that loop is the design work, not a failure.

`sync-artwork-styles.mjs` copies the shape of `D:\projects\tripplanner\tools\sync-cash-defaults.mjs`.
It exports `stableStringify`, `contentHash`, `comparePacks`, `validatePack`, `defaultPaths`,
`loadJsonPack`, `loadJsPack` and `writeJsTwin`. `--write` regenerates the twin.
`validatePack` fails on:

- a provider entry with no `license` string,
- a `license` outside the allow list `LICENSE_ALLOWED`,
- a `license` that still looks like a placeholder, matching `^<.*>$`,
- a role with no `render` or no `deliver` pair,
- a style that lacks `medium`, `palette`, `line` or `composition`,
- an empty `styles` table.

**The allow list is the licence gate.** A present-but-wrong string is the failure mode a
presence check cannot catch, and the value that matters most — `FLUX.1-dev non-commercial` —
is exactly the one that must not ship in a family trip app you may later share.

```js
var LICENSE_ALLOWED = [
  "CreativeML-OpenRAIL-M",
  "OpenRAIL++-M",
  "Apache-2.0",
  "MIT",
  "CC-BY-4.0",
  "CC0-1.0",
]
```

**`flux-comfyui` is out of the pack. Decided, not deferred.** `FLUX.1-dev non-commercial` is not
on the allow list, so the entry would fail the gate the day it landed. The provider is unbuilt
anyway (**K13**, §17 Q4), and an unbuilt provider needs no pack entry — `getProvider("flux-comfyui")`
still returns "provider not built" from the registry, so the `providers` table holds
`sdxl-comfyui` alone. If FLUX is ever wanted, that starts with a licence Kelby buys, and the pack
entry lands with it. Do not widen the list to make the gate green.

`ACTIVE_ARTWORK_PACK_VERSION` lives in
`D:\projects\tripplanner\pb\pb_hooks\artwork_prompt_lib.js`, the way
`ACTIVE_CASH_PACK_VERSION` lives in `cash_planner_lib.js`.

---

## 9. The pure prompt library

`D:\projects\tripplanner\pb\pb_hooks\artwork_prompt_lib.js`. Pure. It requires only
`artwork_style_pack.js` and `catalog.js`.

### 9.1 Signatures and pinned behavior

| Export | Signature | The behavior a test pins |
|---|---|---|
| `subjectFacts` | `(collection, row, spec) -> { name, value }[]` | Reads only names in `spec.facts`, in `spec.facts` order. Skips an empty, null or undefined value. Returns `[]` for a null row. Never throws |
| `subjectKey` | `(collection, row, spec) -> string` | `"<collection>:<v1>/<v2>"` from `spec.subjectKey`. Lower case, ASCII, hyphen separated. Strips accents. Collapses runs of separators. Stable across runs |
| `derivePrompt` | `(facts, style, context) -> { prompt, negative }` | Deterministic assembly, §9.2. Role selects size in the pack. `negative` is the pack's `negative` string, unchanged |
| `resolvePrompt` | `(row, spec, style, context) -> { prompt, negative, source }` | K8 precedence. `source` is `override`, `curated` or `derived` |
| `promptHash` | `(prompt, negative) -> string` | sha256 hex of `stableStringify({ negative, prompt })`. Key order cannot change the hash |
| `seedFor` | `(subjectKey, role, promptHash, attempt) -> number` | uint32. Same four inputs give the same number. A raised `attempt` gives a different number |
| `validateRequest` | `(row, spec, style) -> { ok, errors[] }` | Errors, never throws. See §9.3 |
| `nextStatusAllowed` | `(from, to) -> boolean` | The transition table in §5. Any pair outside it is `false` |
| `provenanceComplete` | `(row) -> { ok, missing[] }` | The eight K14 fields, listed in §9.4. `missing` names each absent field |
| `reproduceCheck` | `(row, spec, style, context) -> { ok, expected, stored }` | Rebuilds the prompt hash from the stored subject and versions, and compares it to `row.prompt_hash` |

### 9.2 The assembly template — `prompt_version` 1

The design fixes the inputs and the determinism, not the wording. This brief fixes the wording.
Any change to it raises `prompt_version`.

```
prompt = [ subjectPhrase, contextPhrase, style.medium, style.composition,
           style.line, palettePhrase ]
         .filter(nonEmpty)
         .join(", ")
```

- `subjectPhrase` = each fact rendered through `FACT_PHRASE`, empty results dropped, joined
  with `", "`.
- `contextPhrase` = `[context.season, context.timeOfDay]`, empty results dropped, joined
  with `", "`.
- `palettePhrase` = `"palette: " + style.palette.join(", ")`.

`FACT_PHRASE` is a fixed map in the library:

| Fact name | Rendered as |
|---|---|
| `port_name`, `country`, `name`, `label` | The value, unchanged |
| `kind` (a day) | `port` → `a harbour town`; `sea` → `open ocean from a ship's rail`; `embark`, `disembark` → `a cruise terminal` |
| `kind` (an occasion) | `dinner` → `a ship dining room`; `show` → `a theatre interior`; `pool` → `a sun deck`; `excursion` → `a shore excursion view`; `lunch` → `a harbour-side table`; `transit`, `other` → `""` |
| `exposure` | `indoor` → `interior light`; `outdoor` → `open air`; `mixed` → `""` |
| `dress_code` | The value, unchanged |
| `date` | `""`. The season already carries the date |
| Any other name | `""` |

**The Halifax case pins this exact string.** Facts `port_name: "Halifax"`, `country: "Canada"`,
`kind: "port"`, `date: "2026-09-29"`; role `postcard`; style `journal-watercolour`; context
`{ season: "early autumn light", timeOfDay: "morning", skinFamily: "paper" }`:

```
Halifax, Canada, a harbour town, early autumn light, morning, loose watercolour and ink wash in a travel journal, one landmark, generous sky, low horizon, wide margin of bare paper, wet-edge bleed, fine pen underdrawing, soft edges, no border, palette: kraft paper, warm cream, journal navy, faded pen red, sea green-grey
```

Derive that string from the §8 recipe when you write the test; do not copy it on faith. If the
pack wording moves, this string moves with it and `prompt_version` rises.

`context` fields carry the tailoring that does not live on the subject row. The library reads no
clock. The caller resolves `season` from the subject date, `timeOfDay` from the occasion start
or the day kind, and `skinFamily` from the pack default. A test supplies a frozen context.

### 9.3 `validateRequest` errors

One error string per failure, all of them collected:

1. `row` is null or undefined.
2. `subject_collection` is not a key of `ARTWORK_OF`.
3. `subject_id` is empty.
4. `role` is not in `spec.roles`.
5. The role has no recipe in the pack's `roles` table.
6. The resolved prompt is empty.

### 9.4 The eight provenance fields (K14)

`provenanceComplete` requires all eight, and the hook freezes exactly these eight once the row
reaches `approved`:

1. `prompt`
2. `prompt_hash`
3. `prompt_version`
4. `style_version`
5. `provider_id`
6. `model_id`
7. `seed`
8. `params_json`

`params_json` is required so a later run can rebuild the graph. `image_sha256`, `width` and
`height` are written by the worker and are **not** in the frozen set: the export step re-reads
the image, and a resize must not need a schema exception. A row missing any of the eight cannot
reach `approved`, and `artwork-review.mjs --approve` refuses it by name. The image file must also
be present.

---

## 10. The worker and the providers

### 10.1 The worker

`D:\projects\tripplanner\tools\artwork-worker.mjs`. It runs on dad2023. It reads `TP_URL`,
`TP_WORKER_EMAIL` and `TP_WORKER_PASSWORD` from the environment. Kelby supplies them from the
existing secrets path. The service user holds editor rights on the trip scope and nothing more.

One pass:

1. Find rows where `status = "requested"`, oldest first, limit `--max-images`.
2. Also reclaim rows where `status = "generating"` and `lease_expires < now`. Write them back to
   `requested` with `attempt` raised.
3. Lease one row: write `status = "generating"` and `lease_expires = now + --lease-minutes`.
4. Call `provider.generate(...)`.
5. On bytes: verify the byte count is above zero and the pixel size equals the role's `render`
   pair. Upload the file. Write `provider_id`, `model_id`, `seed`, `params_json`,
   `image_sha256`, `width`, `height`, and `status = "review"`.
6. On any error, timeout, zero bytes or wrong size: write `status = "failed"`, the error text,
   and `attempt` raised. Release the lease.
7. Print one line per row: id, subject key, provider, seconds, result.

Flags: `--max-images <n>` (default 1), `--lease-minutes <n>` (default 20), `--provider <id>`
(default `sdxl-comfyui`). The worker runs one pass and exits.

**The worker holds no prompt logic.** The prompt is already on the row. The worker reads it.

### 10.2 The provider interface

`D:\projects\tripplanner\tools\artwork-providers\index.mjs` exports `getProvider(id)`. An
unknown id returns a named error, never a throw with no name.

Every provider exports one function:

```js
async function generate({ prompt, negative, seed, width, height, params })
// -> { bytes: Uint8Array, model_id: string, params: object }
```

`sdxl-comfyui` is the default (**K13**). `flux-comfyui` is the alternate. **Ship the interface
only.** Do not write `flux-comfyui.mjs` until `sdxl-comfyui` proves insufficient for a hero
image. `getProvider("flux-comfyui")` returns the named error "provider not built". This is a
default; a ruling can still change it (§17, Q4).

### 10.3 The ComfyUI call shape on dad2023

`D:\projects\tripplanner\tools\artwork-providers\sdxl-comfyui.mjs`. ComfyUI runs headless on
dad2023 and answers over Tailscale. The base URL comes from `TP_COMFY_URL`.

**dad2023 is `100.124.92.80`** on the tailnet, verified with `tailscale status` on 2026-08-13.
SERVER-2019 is `100.102.12.105`. The port is ComfyUI's default, `8188`.

```
TP_COMFY_URL=http://100.124.92.80:8188   # from any tailnet machine
TP_COMFY_URL=http://127.0.0.1:8188       # when the worker runs on dad2023 itself
```

The worker normally runs **on** dad2023, so `127.0.0.1` is the usual value; the tailnet address
matters when you drive the worker from another machine. ComfyUI was not listening on 8188 when
this brief was written — start it before Stage 3, item 3.5, and let the provider fail with a
named connection error rather than a hang if it is down.

The graph template is a saved ComfyUI API-format workflow at
`D:\projects\tripplanner\tools\artwork-providers\graphs\sdxl-postcard.json`. The provider injects
values into named slots. It never builds a graph from nothing.

| Slot | Node | Field |
|---|---|---|
| Positive prompt | `CLIPTextEncode` node named `positive` | `inputs.text` |
| Negative prompt | `CLIPTextEncode` node named `negative` | `inputs.text` |
| Seed | `KSampler` | `inputs.seed` |
| Steps, cfg, sampler | `KSampler` | `inputs.steps`, `inputs.cfg`, `inputs.sampler_name` |
| Size | `EmptyLatentImage` | `inputs.width`, `inputs.height` |
| Style LoRA | `LoraLoader` | `inputs.lora_name` |

Three calls:

1. `POST <base>/prompt` with body `{ "prompt": <graph>, "client_id": "<uuid>" }`.
   The reply carries `prompt_id`.
2. `GET <base>/history/<prompt_id>` on a fixed interval until `outputs` appears, or until the
   timeout. The timeout is a flag, default 600 seconds.
3. `GET <base>/view?filename=<f>&subfolder=<s>&type=output` for the bytes.

Split the file so the gate can test it. `buildGraph(template, values)` and
`parseHistory(historyJson)` are pure and exported. `postPrompt`, `pollHistory` and `fetchView`
hold the only `fetch` calls, and each one is a thin wrapper.

**How the wrappers stay out of the coverage average.** A gate run has no ComfyUI, so the three
wrappers can never execute there, and `node --test --experimental-test-coverage` counts every
file a run loads. Saying "they are not covered" does not satisfy the floor — it just moves the
failure to the gate. Do this instead:

- Put the three wrappers in their own file,
  `D:\projects\tripplanner\tools\artwork-providers\comfy-http.mjs`. Nothing else lives there.
- Add `--test-coverage-exclude=tools/artwork-providers/comfy-http.mjs` to the `ArgumentList` in
  `D:\projects\tripplanner\tools\verify.ps1`, on the line that already carries the other excludes.
- Every decision — retry, timeout, status reading, error text — lives in `buildGraph`,
  `parseHistory`, or a new pure `nextPoll(state)`. The wrappers hold a `fetch` and a return.
- The header of `comfy-http.mjs` names the exclusion and names item 3.5 as its proof.

One excluded file with no logic is honest. An uncovered file inside the average is not. If any
other tool file lands under the floor, name the exact lines and report the real number
(`CLAUDE.md` §2). Never widen the exclude list to make a red gate green.

---

## 11. The command-line tools

Run each one through the wrapper:

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "node tools/<tool>.mjs <flags>"
```

| Tool | Invocation | What it does |
|---|---|---|
| `tools\sync-artwork-styles.mjs` | `node tools/sync-artwork-styles.mjs`<br>`node tools/sync-artwork-styles.mjs --write` | Compares the pack JSON to the JS twin on `pack_version` and a content hash. Runs `validatePack`. Exits nonzero on drift. `--write` regenerates the twin |
| `tools\artwork-request.mjs` | `node tools/artwork-request.mjs --subject days:<id> --role postcard --as <users id>`<br>`node tools/artwork-request.mjs --trip <id> --as <users id>`<br>`node tools/artwork-request.mjs --subject days:<id> --role postcard --retry`<br>`node tools/artwork-request.mjs --subject days:<id> --role postcard --prompt-override "..."` | Creates a thin `requested` row. The hook stamps the prompt, versions, seed, and attempt. `--retry` creates a new row with `supersedes` set and `attempt` raised. It does not change the old row |
| `tools\artwork-worker.mjs` | `node tools/artwork-worker.mjs --max-images 5 --provider sdxl-comfyui` | §10.1. Runs on dad2023 |
| `tools\artwork-review.mjs` | `node tools/artwork-review.mjs --summary`<br>`node tools/artwork-review.mjs --list`<br>`node tools/artwork-review.mjs --approve <id>`<br>`node tools/artwork-review.mjs --reject <id> --note "<reason>"` | `--summary` prints a count per status. `--list` prints each row in `review` and writes its image to a temp path, then opens it. `--approve` refuses a row with incomplete provenance |
| `tools\export-artwork-bundle.mjs` | `node tools/export-artwork-bundle.mjs`<br>`node tools/export-artwork-bundle.mjs --dry-run` | Converts each approved image to the role's `deliver` size as WebP, names it `<key>.<hash8>.webp`, writes it plus `artwork_manifest.json` into `D:\projects\tripplanner\client\assets\artwork\`, marks the row `published`, marks an older row for the same subject and role `superseded`, and removes a stale file the manifest does not name. Prints published, superseded and removed counts |
| `tools\artwork-reproduce.mjs` | `node tools/artwork-reproduce.mjs --id <artwork_id>` | Rebuilds the prompt from the stored subject and the stored versions. Asserts the rebuilt hash matches `prompt_hash`. Exits nonzero on a mismatch. It does not assert pixel equality (**K15**) |

**Approval is a command line** (§17, Q9). There is no review page in this brief.

The manifest shape:

```json
{
  "bundle_version": "2026.08.13.1",
  "style_version": "2026.08.1",
  "entries": {
    "day4-halifax": { "file": "day4-halifax.7f3a91c2.webp", "w": 1080, "h": 720, "sha256": "…" }
  }
}
```

Brief 06b's downloader must satisfy this same shape. Do not change it without a ruling.

`bundle_version` is `<UTC date>.<n>`: the date the export ran, and `n` counting from 1 for that
date. `export-artwork-bundle.mjs` reads the existing manifest, and raises `n` when the date
matches. The client never parses it; it exists so two bundles from one day are tellable apart.

---

## 12. The client change

**Fixture key.** `D:\projects\tripplanner\client\fixtures\escape_day6.json` gains two keys on the
day object:

```json
"artworkKey": "day4-halifax",
"dayKind": "port",
```

The `design fixture - not sync` label stays. `dayKind` is new; the fixture carries no day kind
today, and **K19** tier 2 needs one. See §22.

**Parser and fixture.** `D:\projects\tripplanner\client\src\fixture\TripData.h` gains
`QString artworkKey` and `QString dayKind`.
`D:\projects\tripplanner\client\src\fixture\TripDataParser.cpp` reads both.
`D:\projects\tripplanner\client\src\fixture\FixtureTrip.h` and `.cpp` gain the two getters, plus
`bool loadManifest(const QString &path)` and `ArtworkEntry manifestEntry(const QString &key) const`.
`FixtureTrip` loads `qrc:/qt/qml/TripPlanner/assets/artwork/artwork_manifest.json` on first use.
A missing or unparseable manifest leaves the table empty and returns false. It never throws and
it never crashes.

**ViewModel property.** `D:\projects\tripplanner\client\src\TodayViewModel.h` gains:

```cpp
Q_PROPERTY(QString heroSource READ heroSource NOTIFY journalChanged)
```

`heroSource()` applies the **K19** three-tier fallback, in this order:

1. The fixture's `artworkKey` resolves to a manifest entry →
   `qrc:/qt/qml/TripPlanner/assets/artwork/<entry.file>`.
2. No entry, but `dayKind` is one of `port`, `sea`, `embark`, `disembark` →
   `qrc:/qt/qml/TripPlanner/assets/placeholders/plate_<dayKind>.webp`.
3. Neither → an empty string. QML paints the flat plate behind the `Image`.

QML computes nothing (**K17**). It binds.

**QML binding.** `D:\projects\tripplanner\client\qml\components\JournalPhoto.qml` line 21
changes from the hard-coded path to `source: Today.heroSource`. Add a `Rectangle` in the
`Skin.frame` colour behind the `Image`, at the same geometry, so tier 3 paints a flat plate and
never an empty frame. Keep `fillMode: Image.PreserveAspectCrop`, so no image stretches.

**The scrim (K20).** The caption sits on the polaroid frame, below the image. It needs no scrim.
The **passport stamp** sits over the photograph and does need one. Add a `Rectangle` inside the
`stamp` item, behind its border and text, in a new `Skin.scrim` token.

**The scrim token is opaque, and the Rectangle carries `opacity: 1.0`.** This is not a style
preference; it is what makes the gate's number the viewer's number.
`D:\projects\tripplanner\client\tools\contrast_check.py` parses six-digit opaque hex out of
`SkinCatalogue.cpp` and has no alpha compositing and no image reader. A token declared at, say,
70% and then drawn inside an item that already carries `opacity: 0.90` composites twice, and the
gate measures neither result. So: pick the colour the viewer actually sees, pre-composited,
and write that opaque hex into the catalogue. The `stamp` item's existing `opacity` must not sit
above the scrim Rectangle — reparent the stamp text and border if it does.

**Per-skin values are part of this item, not a follow-up.** One value cannot serve every skin:
`plain.penRed` is `#000000` (`client/src/theme/SkinCatalogue.cpp:109`), which needs a light
scrim, while Night ashore needs a dark one. Choose five values so that `penRed on scrim` clears
`BODY_FLOOR` on all five skins, and run the contrast gate before you write the QML. If a skin
cannot clear the floor with a scrim the design tolerates, stop and ask Kelby — do not lower the
floor.

**CMake.** `D:\projects\tripplanner\client\CMakeLists.txt` adds the bundle files and the
placeholder plates to the `RESOURCES` list of `qt_add_qml_module`. The network `FATAL_ERROR`
guard stays exactly as it is. WebP support is a Qt image plugin question, not a link question on
a shared Qt build; §22 records what the design assumed. Pin it with a test instead:
`tst_fixture_trip.cpp` asserts `QImageReader::supportedImageFormats()` contains `webp`.

---

## 13. The work — staged delivery

Every stage leaves both gates green. Every item names the failing test first, then the files,
then the production change. **Write the test. Run it. See it fail. Then write the code.**

The two gate commands, in the form you must use:

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\client\tools\verify-ui.ps1
```

---

### Stage 1 — one real postcard, no server change

**Title:** Add the artwork style pack, the pure prompt library, and one Halifax postcard.

**Not in this stage:** the collection, the hook, the worker, the review command.

#### 1.1 The pack twin gate

| | |
|---|---|
| **Test first** | `D:\projects\tripplanner\tests\artwork\style_pack.test.js`. Six cases: a matching pair passes; a `pack_version` drift fails and names the issue; a content-hash drift fails and names the issue; a missing twin fails and names the file path; a provider entry with no `license` fails; a role with no `render` or `deliver` fails. Run it. It fails: the module does not exist |
| **Then build** | `D:\projects\tripplanner\data\artwork_styles\packs\2026.08.1.json` (§8)<br>`D:\projects\tripplanner\pb\pb_hooks\artwork_style_pack.js` (generated with `--write`)<br>`D:\projects\tripplanner\tools\sync-artwork-styles.mjs`<br>`D:\projects\tripplanner\pb\pb_hooks\artwork_prompt_lib.js` — this item adds `ACTIVE_ARTWORK_PACK_VERSION` only |

#### 1.2 The pure prompt library

| | |
|---|---|
| **Test first** | `D:\projects\tripplanner\tests\artwork\prompt.test.js`. Every case in §13 Seam 3, including the exact Halifax string from §9.2. Run it. It fails: the exports do not exist |
| **Then build** | `D:\projects\tripplanner\pb\pb_hooks\artwork_prompt_lib.js` — the ten exports in §9.1, `FACT_PHRASE`, and the transition table |

#### 1.3 The gate list

This item is gate configuration, not behavior. It carries no test of its own; the gate run is
the check. Edit `D:\projects\tripplanner\tools\verify.ps1`:

- Add a `tools/sync-artwork-styles.mjs` call **after** the packing twin call Brief 07 adds, or
  after the cash call if Brief 07 has not landed. Same fail-closed shape.
- Append `tests/artwork/style_pack.test.js` and `tests/artwork/prompt.test.js` to the explicit
  `ArgumentList`, after any packing paths already there.
- Add `--test-coverage-exclude=tools/artwork-providers/comfy-http.mjs` (§10.3).
- Update the synopsis to Briefs 01–08. If Brief 07 has not landed, write 01–06 plus 08 — do not
  claim a slice that is not in the gate.
- Keep the file ASCII only.
- **Read the whole file before you edit it.** Brief 07 edits the same three regions. A merge that
  drops its twin call or its test paths is invisible until a gate run, and this item has no test.
  After the edit, run the gate and count the test files in the output.

#### 1.4 One Halifax postcard, by hand

No test. This is a manual render.

1. Take the exact prompt string from §9.2. It is the value `tests\artwork\prompt.test.js` pins.
2. Render it on dad2023 in ComfyUI at 1536x1024, with the illustration checkpoint and the
   watercolour/ink LoRA that serves `journal-watercolour`. Record the LoRA file name — it becomes
   `model_id` on the row, and Stage 3's graph slot reads it.
3. **Render three candidates, not one.** Same prompt, three seeds. Check each against the rules
   in §8: paper-and-ink, nothing saturated, no painted border or tape, subject off the extreme
   edges so `PreserveAspectCrop` cannot cut it, and a quiet corner where the stamp lands. Discard
   any that break a rule and re-roll — do not show Kelby a candidate you already know is wrong.
4. Put each survivor on the real Today page and capture it, to
   `D:\projects\tripplanner\client\docs\look-lock\halifax-candidate-<n>.png`. **Show Kelby the
   captures, not the JSON and not the raw renders.** He picks one. That is the pack approval
   (§8). If he rejects all three, change the style words, raise nothing, and render three more.
5. Resize the chosen one to 1080x720 and save as WebP, at about 300 KB.
6. Compute the sha256. Name the file `day4-halifax.<first 8 hex>.webp`.
7. Write it and a hand-built `artwork_manifest.json` (§11) into
   `D:\projects\tripplanner\client\assets\artwork\`. Delete the two rejected captures and their
   renders; they are scratch.
8. Draw four generic plates as WebP into
   `D:\projects\tripplanner\client\assets\placeholders\`: `plate_port.webp`, `plate_sea.webp`,
   `plate_embark.webp`, `plate_disembark.webp`. These read as blank journal stock, not as
   pictures: kraft `#E8DCC6` with the paper grain and nothing else. A plate is what the traveler
   sees when a port has no postcard yet, so it must look deliberate.

#### 1.5 The fixture key

| | |
|---|---|
| **Test first** | Add cases to `D:\projects\tripplanner\client\tests\tst_fixture_trip.cpp`: `artworkKey()` returns `day4-halifax`; `dayKind()` returns `port`; both return an empty string when the JSON omits them. Run it. It fails: the getters do not exist |
| **Then build** | `D:\projects\tripplanner\client\fixtures\escape_day6.json`<br>`D:\projects\tripplanner\client\src\fixture\TripData.h`<br>`D:\projects\tripplanner\client\src\fixture\TripDataParser.cpp`<br>`D:\projects\tripplanner\client\src\fixture\FixtureTrip.h` and `.cpp` |

#### 1.6 The manifest loader

| | |
|---|---|
| **Test first** | Add cases to `D:\projects\tripplanner\client\tests\tst_fixture_trip.cpp`: a good manifest resolves a key to a file, a width and a height; an absent key returns an empty entry; a manifest that is not valid JSON returns false and leaves the table empty; a missing manifest file returns false. Also assert `QImageReader::supportedImageFormats()` contains `webp`. Run it. It fails: `loadManifest` does not exist |
| **Then build** | `D:\projects\tripplanner\client\src\fixture\FixtureTrip.h` and `.cpp` — `ArtworkEntry`, `loadManifest`, `manifestEntry` |

#### 1.7 `heroSource`

| | |
|---|---|
| **Test first** | Add cases to `D:\projects\tripplanner\client\tests\tst_view_models.cpp`: the four Seam 8 cases in §13. Run it. It fails: the property does not exist |
| **Then build** | `D:\projects\tripplanner\client\src\TodayViewModel.h` and `.cpp` |

#### 1.8 The QML binding and the scrim

| | |
|---|---|
| **Test first** | `D:\projects\tripplanner\client\tests\qml\tst_journal_photo.qml`. `tst_qml` picks up every `tst_*.qml` in that directory. Cases: with the Halifax fixture loaded, the `Image` source is the resolved string `qrc:/qt/qml/TripPlanner/assets/artwork/day4-halifax.<hash8>.webp` and `status !== Image.Error`; with no manifest entry the source is the `plate_port.webp` path; the plate rectangle sits behind the image and fills its geometry; the scrim Rectangle sits behind the stamp text, fills the stamp bounds, and reports `opacity === 1.0`. Run it. It fails.<br>**Do not** assert `source === Today.heroSource` or that the scrim colour equals `Skin.scrim`. Those compare a binding to itself and pass whatever the binding holds |
| **Then build** | `D:\projects\tripplanner\client\qml\components\JournalPhoto.qml`<br>`D:\projects\tripplanner\client\src\theme\SkinCatalogue.cpp` and `.h` — the `scrim` token on all five skins<br>`D:\projects\tripplanner\client\qml\theme\Theme.qml` — expose it |

#### 1.9 The client gate

| | |
|---|---|
| **Test first** | Run `client\tools\verify-ui.ps1`. It passes with no manifest check, so it cannot catch a broken bundle. Add the checks, then break the manifest on purpose once and confirm the gate fails |
| **Then build** | `D:\projects\tripplanner\client\CMakeLists.txt` — add `assets/artwork/artwork_manifest.json`, the postcard file, and the four plates to `RESOURCES`<br>`D:\projects\tripplanner\client\tools\verify-ui.ps1` — the manifest check and the orphan check (§14)<br>`D:\projects\tripplanner\client\tools\contrast_check.py` — add the `penRed on scrim` pair |

#### Stage 1 — definition of done

| Command | Observable result |
|---|---|
| `powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify.ps1` | `PASS  migrations 9/9  collections 31/31 ruled  assertions N/N  coverage line >= 99 branch >= 95`, with `sync-artwork-styles` printing `OK` above it. Stage 1 adds no migration and no collection, so these are Brief 07's numbers — 8/8 and 30/30 if Brief 07 has not landed (§3.1) |
| `powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\client\tools\verify-ui.ps1` | `PASS no-network`, `PASS manifest`, `PASS artwork-orphans`, then `PASS verify-ui tests N/N coverage line >= 99` |
| `powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "& 'D:\projects\tripplanner\client\build\TripPlannerApp.exe'"` | The Today page paints the Halifax postcard under the tape, in all five skins. The stamp reads against its scrim |

Stage 1 changes neither count. Whatever the gate printed before Stage 1, it prints after.

---

### Stage 2 — the collection and the lifecycle

**Title:** Add the `artworks` collection, the subject-scope check, and the request, review and
export tools.

#### 2.1 Pin the rule strings

| | |
|---|---|
| **Test first** | `D:\projects\tripplanner\tests\artwork\catalog.test.js`. First cases: the five rule strings on the live `days` collection equal the T1 strings in §6.2, character for character. Run it against the current tree. It passes — this is a characterization test, and it is what lets 010 declare the strings inline without drifting from `002` |
| **Then build** | Nothing. `002_collections.js` is not touched by this brief (§6.1) |

The same test file later asserts the strings on `artworks` equal the strings on `days`. That pair
of assertions is the whole guard. There is no shared rule module.

#### 2.2 The `ARTWORK_OF` table

| | |
|---|---|
| **Test first** | Add the Seam 2 cases to `D:\projects\tripplanner\tests\artwork\catalog.test.js`: every key names a real collection; every `facts` entry names a real field on that collection; every `roles` entry has a recipe in the pack; an unknown role fails and names the role; an empty `facts` list fails. Run it. It fails: `ARTWORK_OF` does not exist |
| **Then build** | `D:\projects\tripplanner\pb\pb_hooks\catalog.js` — `ARTWORK_OF` with the `days` entry only, and the `artworks` line in `AFTER_WRITE` |

#### 2.3 The migration

| | |
|---|---|
| **Test first** | `D:\projects\tripplanner\tests\artwork\integration.test.js`. First case: an editor creates an `artworks` row on the Scope A Halifax day, and it stores. Run it. It fails: the collection does not exist |
| **Then build** | `D:\projects\tripplanner\pb\pb_migrations\010_artworks.js` — §6.2, inline T1 rules in the shape of `003_reminders.js:99`, plus the partial unique index in §7 |

#### 2.4 The subject-scope check

| | |
|---|---|
| **Test first** | Add the scope cases to `integration.test.js`: a Scope A subject with a Scope B scope returns 400; an unknown `subject_id` returns 400; a collection outside `ARTWORK_OF` returns 400; a scope change after create is rejected, including for the superuser; a member who is not an editor gets 403; a user who belongs to **both** Scope A and Scope C lists the Scope A artwork; a Scope C member who is not in Scope A lists nothing; an outsider lists nothing. Run them. They fail |
| **Then build** | `D:\projects\tripplanner\pb\pb_hooks\scope_lib.js` — `assertArtworkSubjectScope`, plus its `AFTER_WRITE_IMPL` entry |

#### 2.5 The lifecycle hook

| | |
|---|---|
| **Test first** | Add the lifecycle cases to `integration.test.js`: `requested` to `approved` in one write returns 400; `approved` with incomplete provenance returns 400 and names each missing field; a provenance edit after `approved` returns 400. Add the pure cases to `prompt.test.js` for `nextStatusAllowed` and `provenanceComplete`. Run them. They fail |
| **Then build** | `D:\projects\tripplanner\pb\pb_hooks\artwork.pb.js` — thin. On create it resolves the prompt and stamps the versions. On update it calls `nextStatusAllowed` and `provenanceComplete`, and freezes the eight provenance fields once the row is `approved`. It loads the library inside the callback with ``require(`${__hooks}/artwork_prompt_lib.js`)`` |

#### 2.6 Request and review

| | |
|---|---|
| **Test first** | Add cases to `integration.test.js`: `--subject days:<id> --role postcard` creates one `requested` row with a resolved prompt, a `prompt_hash`, a `prompt_version` and a `style_version`; a second identical request is refused, not duplicated; `--retry` creates a new row with `supersedes` set and `attempt` raised; `--approve` on a row with incomplete provenance is refused; `--reject` stores the note. Run them. They fail |
| **Then build** | `D:\projects\tripplanner\tools\artwork-request.mjs`<br>`D:\projects\tripplanner\tools\artwork-review.mjs`<br>Each one exports its pure core, so the tests call functions and not a shell |

#### 2.7 Export and reproduce

| | |
|---|---|
| **Test first** | `D:\projects\tripplanner\tests\artwork\export.test.js`. The six Seam 7 cases in §13. Add the `reproduceCheck` cases to `prompt.test.js`: a matching hash passes; a moved pack version fails and reports both hashes. Run them. They fail |
| **Then build** | `D:\projects\tripplanner\tools\export-artwork-bundle.mjs`<br>`D:\projects\tripplanner\tools\artwork-reproduce.mjs` |

#### 2.8 The gate list

Gate configuration; no test of its own. Append to the explicit `ArgumentList` in
`D:\projects\tripplanner\tools\verify.ps1`:

- `tests/artwork/catalog.test.js`
- `tests/artwork/integration.test.js`
- `tests/artwork/export.test.js`

#### Stage 2 — definition of done

| Command | Observable result |
|---|---|
| `powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify.ps1` | `PASS  migrations 10/10  collections 32/32 ruled  assertions N/N  coverage line >= 99 branch >= 95` |
| `powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "node tools/artwork-review.mjs --summary"` | One line per status, with a count |
| `powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\client\tools\verify-ui.ps1` | `PASS verify-ui` — unchanged from Stage 1 |

---

### Stage 3 — the worker and the providers

**Title:** Add the artwork worker, the provider interface, and the ComfyUI provider on dad2023.

#### 3.1 The provider registry

| | |
|---|---|
| **Test first** | `D:\projects\tripplanner\tests\artwork\provider.test.js`. Cases: the fake provider and `sdxl-comfyui` satisfy the same signature; an unknown `provider_id` returns a named error and does not throw; `getProvider("flux-comfyui")` returns "provider not built"; a provider never receives a fact outside the allow list, asserted on the call arguments. Run it. It fails |
| **Then build** | `D:\projects\tripplanner\tools\artwork-providers\index.mjs`<br>`D:\projects\tripplanner\tools\artwork-providers\fake.mjs` — the test provider, deterministic bytes |

#### 3.2 The graph builder and the history parser

| | |
|---|---|
| **Test first** | Add cases to `provider.test.js`: `buildGraph` injects the prompt, the negative, the seed, the size and the LoRA into the named slots and touches nothing else; a template with a missing slot fails and names the slot; `parseHistory` returns the filename, the subfolder and the type; a history with no `outputs` returns null; a history with an error node returns the error text. Run them. They fail |
| **Then build** | `D:\projects\tripplanner\tools\artwork-providers\sdxl-comfyui.mjs` — the pure half<br>`D:\projects\tripplanner\tools\artwork-providers\graphs\sdxl-postcard.json` |

#### 3.3 The network wrappers

`postPrompt`, `pollHistory` and `fetchView` hold the only `fetch` calls. Each one is three
lines. The gate cannot reach a ComfyUI instance, so these three are untested by the gate. Item
3.5 is their proof. Say so in the file header, and keep every line of logic out of them.

#### 3.4 The worker loop

| | |
|---|---|
| **Test first** | `D:\projects\tripplanner\tests\artwork\worker.test.js`, against the fake provider. The nine Seam 5 cases in §13. Run them. They fail |
| **Then build** | `D:\projects\tripplanner\tools\artwork-worker.mjs` — §10.1 |

#### 3.5 The live run on dad2023

No test. This is the proof of the three network wrappers.

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "node tools/artwork-request.mjs --subject days:<halifax_id> --role postcard"
powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "node tools/artwork-worker.mjs --max-images 1"
powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "node tools/artwork-review.mjs --summary"
```

#### 3.6 The gate list

Append `tests/artwork/worker.test.js` and `tests/artwork/provider.test.js` to the explicit
`ArgumentList` in `D:\projects\tripplanner\tools\verify.ps1`.

#### Stage 3 — definition of done

| Command | Observable result |
|---|---|
| `powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify.ps1` | `PASS  migrations 10/10  collections 32/32 ruled  assertions N/N  coverage line >= 99 branch >= 95`, with all seven artwork test files in the list |
| `powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "node tools/artwork-worker.mjs --max-images 1"` | One line: id, subject key, `sdxl-comfyui`, seconds, `review`. The row moves to `review` with a file attached |
| `powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "node tools/artwork-review.mjs --summary"` | `review 1` |

---

### Stage 4 — generalise and batch

**Title:** Add occasions to the table, generate the Escape set, and export one bundle.

#### 4.1 Occasions

| | |
|---|---|
| **Test first** | Extend `catalog.test.js`: the `occasions` entry passes every Seam 2 case, including the scoped-collection case. Extend `prompt.test.js`: a dinner occasion with a frozen context produces an exact prompt; an occasion with no `label` still produces a valid prompt with no double comma; an accented subject value gives an ASCII slug. Run them. They fail |
| **Then build** | `D:\projects\tripplanner\pb\pb_hooks\catalog.js` — the `occasions` entry in §7. **Not `places`** — it is unscoped T5 and needs a ruling (§7) |

#### 4.2 One image per occasion kind

| | |
|---|---|
| **Test first** | Extend `export.test.js`: two occasions of the same `kind` share one `subject_key`, so the bundle holds one file and both keys resolve to it. Run it. It fails |
| **Then build** | Nothing new in the tool. The collapse lives in the table: `occasions` carries `subjectKey: ["kind"]` (§7), and `subjectKey()` reads it like any other entry. This is a default; a ruling can still change it (§17, Q10) |

#### 4.3 The batch

No test. This is the render run.

1. Request the day postcards first (§17, Q5). Then request the occasions.
2. Run the worker with `--max-images 20` on dad2023.
3. Review the set in one sitting with `node tools/artwork-review.mjs --list`.
4. Export one bundle.
5. Add every new file to `RESOURCES` in `D:\projects\tripplanner\client\CMakeLists.txt`.

#### Stage 4 — definition of done

| Command | Observable result |
|---|---|
| `powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "node tools/artwork-review.mjs --summary"` | `review 0`, and `approved` plus `published` accounting for every requested row |
| `powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "node tools/export-artwork-bundle.mjs"` | `published N  superseded M  removed K`, and `artwork_manifest.json` holds N entries |
| `powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\client\tools\verify-ui.ps1` | `PASS manifest`, `PASS artwork-orphans`, `PASS verify-ui` |
| `powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\projects\tripplanner\tools\verify.ps1` | `PASS  migrations 10/10  collections 32/32 ruled` |

---

### Stage 5 — sync delivery

**Not built in Brief 08.** It depends on Brief 06b. Brief 08 proves the manifest shape and the
`heroSource` contract that Brief 06b's downloader must satisfy.

The contract Brief 06b inherits:

1. The manifest shape in §11 does not change.
2. `heroSource` returns a `file://` path instead of a `qrc:` path. Nothing else in the ViewModel
   changes.
3. The bundle moves from the QRC to the application data directory. The application binary then
   stays one size no matter how many trips the phone carries.

Stage 5 is **not optional in the product** (**K16**, Kelby's ruling on Q8). It is out of scope
here.

---

## 14. Test plan by seam

Every seam gets expected cases, edge cases, and error or boundary cases. All three, every seam.

### Seam 1 — pack JSON to JS twin · `D:\projects\tripplanner\tests\artwork\style_pack.test.js`

| Class | Case | Expect |
|---|---|---|
| Expected | Matching JSON and twin | `comparePacks` ok |
| Expected | `--write` regenerates a twin that then matches | ok |
| Edge | A style with an empty `curated` table | ok |
| Error | `pack_version` drift | Nonzero exit, named issue |
| Error | Content-hash drift | Nonzero exit, named issue |
| Error | Missing twin | Fail with the file path |
| Error | A provider entry with no `license` | Fail |
| Error | A role with no `render` or no `deliver` | Fail |
| Boundary | An empty `styles` table | Fail |

### Seam 2 — `ARTWORK_OF` to schema · `D:\projects\tripplanner\tests\artwork\catalog.test.js`

| Class | Case | Expect |
|---|---|---|
| Expected | Every key names a real collection | Pass |
| Expected | Every `facts` entry names a real field on that collection | Pass |
| Expected | Every `roles` entry has a recipe in the pack | Pass |
| Expected | The five T1 rules on `days` and on `artworks` are identical strings | Pass |
| Expected | Every key names a collection that **has** a `scope` field | Pass — this is what keeps `places` out (§7) |
| Edge | A subject type with two roles | Both resolve |
| Error | An unknown role in the table | Fail with the role name |
| Error | A `facts` entry that names no field | Fail with the field name |
| Error | A key naming an unscoped T5 collection, e.g. `places` | Fail, and name the collection |
| Boundary | An empty `facts` list | Fail |

### Seam 3 — pure prompt library · `D:\projects\tripplanner\tests\artwork\prompt.test.js`

| Class | Case | Expect |
|---|---|---|
| Expected | Halifax port day, frozen context | The exact string in §9.2 |
| Expected | Curated key present, no override | `source` is `curated` |
| Expected | `prompt_override` set | `source` is `override` |
| Expected | Neither present | `source` is `derived` |
| Expected | `nextStatusAllowed` on every legal pair in §5 | `true` |
| Expected | `provenanceComplete` on a full row | `ok` |
| Expected | `reproduceCheck` on a matching row | `ok` |
| Edge | A sea day with no `port_name` | A valid prompt, no empty fragment, no double comma |
| Edge | A field on the row outside `facts` | Absent from the prompt |
| Edge | `subjectKey` with accents and spaces | An ASCII slug, stable |
| Edge | `promptHash` with the keys in the other order | The same hash |
| Edge | `seedFor` with the same inputs twice | The same uint32 |
| Edge | `seedFor` with `attempt` raised | A different uint32 |
| Error | An unknown collection | `validateRequest` errors, no throw |
| Error | A role outside `spec.roles` | `validateRequest` errors |
| Error | `nextStatusAllowed` on every illegal pair | `false` |
| Error | `provenanceComplete` with one field absent | Not ok, `missing` names it |
| Error | `reproduceCheck` after a pack version move | Not ok, both hashes reported |
| Boundary | A null row and an undefined row | Errors, no throw |

### Seam 4 — hook to PocketBase · `D:\projects\tripplanner\tests\artwork\integration_hooks.test.js` and `D:\projects\tripplanner\tests\artwork\integration_request.test.js`

| Class | Case | Expect |
|---|---|---|
| Expected | Create with a Scope A subject and a Scope A scope | Stored |
| Expected | `artwork-request.mjs` creates one `requested` row with a full prompt record | Stored |
| Expected | `--retry` creates a new row with `supersedes` and a raised `attempt` | Stored |
| Expected | A user in both Scope A and Scope C lists the Scope A artwork | Allowed — T1 reads on membership |
| Edge | A Scope C member who is not in Scope A lists it | Empty |
| Edge | A second live request for one `(subject_key, role)` | Refused by the partial unique index, not duplicated |
| Edge | A retry after a `rejected` row for the same key | Allowed — terminal rows are outside the index |
| Edge | An outsider lists any artwork | Empty |
| Error | Create with a Scope A subject and a Scope B scope | 400 |
| Error | Create naming a `subject_id` that does not exist | 400 |
| Error | Create naming a collection outside `ARTWORK_OF` | 400 |
| Error | A scope change after create, including as superuser | 400 |
| Error | `requested` to `approved` in one write | 400 |
| Error | `approved` with incomplete provenance | 400, each missing field named |
| Error | A provenance edit after `approved` | 400 |
| Error | A member who is not an editor creates a row | 403 |
| Error | `--approve` on a row with incomplete provenance | Refused |
| Boundary | `--reject` with an empty note | Refused |

### Seam 5 — worker to queue · `D:\projects\tripplanner\tests\artwork\worker_queue.test.js`, `D:\projects\tripplanner\tests\artwork\worker_lease.test.js`, and `D:\projects\tripplanner\tests\artwork\worker_helpers.test.js` (fake provider)

| Class | Case | Expect |
|---|---|---|
| Expected | One `requested` row | Leased, generated, moved to `review` |
| Expected | The row carries all eight provenance fields after the run | Pass |
| Edge | A lease already held and unexpired | Skipped |
| Edge | A lease expired | Reclaimed, `attempt` raised |
| Edge | `--max-images 1` with three rows | Exactly one row processed |
| Edge | No rows | Clean exit zero |
| Error | The provider throws | `failed` with the error text, `attempt` raised |
| Error | The provider times out | `failed`, the lease released |
| Error | The provider returns the wrong pixel size | `failed`, the size named |
| Boundary | The provider returns zero bytes | `failed`, no file attached |

### Seam 6 — provider interface · `D:\projects\tripplanner\tests\artwork\provider.test.js`

| Class | Case | Expect |
|---|---|---|
| Expected | The fake provider and `sdxl-comfyui` satisfy the same signature | Pass |
| Expected | `buildGraph` injects prompt, negative, seed, size and LoRA | The named slots only |
| Expected | `parseHistory` returns filename, subfolder and type | Pass |
| Edge | A provider receives only allow-listed facts | Asserted on the call arguments |
| Edge | A history with no `outputs` yet | `null`, no throw |
| Error | An unknown `provider_id` | A named error, no throw |
| Error | `getProvider("flux-comfyui")` | "provider not built" |
| Error | A graph template with a missing slot | Fail, the slot named |
| Boundary | A history that carries an error node | The error text returned |

### Seam 7 — export to client assets · `D:\projects\tripplanner\tests\artwork\export.test.js`

| Class | Case | Expect |
|---|---|---|
| Expected | One approved row | One file plus one manifest entry, sha256 matching |
| Expected | The file name carries the content hash | Pass |
| Expected | `--dry-run` writes nothing | Pass |
| Edge | Two approved rows for one subject and role | The newer publishes, the older becomes `superseded` |
| Edge | Two occasions of one `kind` | One file, two keys resolving to it |
| Edge | A row in `review` | Not exported |
| Edge | A stale file with no manifest entry | Removed, and reported |
| Error | A manifest entry with no file | Fail, nonzero exit |
| Boundary | No approved rows | Clean exit zero, an empty `entries` table |

### Seam 8 — fixture to ViewModel · `D:\projects\tripplanner\client\tests\` (CTest)

| Class | Case | Expect |
|---|---|---|
| Expected | `artworkKey` present in the manifest | `heroSource` is the `qrc:` path |
| Edge | `artworkKey` absent, `dayKind` known | The generic plate for the day kind |
| Edge | `artworkKey` empty and `dayKind` unknown | An empty string; QML paints the flat plate |
| Error | The manifest fails to parse | An empty string, no crash |
| Boundary | A manifest entry naming a file the QRC does not hold | An empty string, no broken image |

### Seam 9 — ViewModel to QML · `D:\projects\tripplanner\client\tests\qml\` and look-lock capture

| Class | Case | Expect |
|---|---|---|
| Expected | Halifax fixture loaded | `Image.source` is the resolved `qrc:` artwork path and `status !== Image.Error` |
| Expected | No manifest entry, `dayKind` is `port` | `Image.source` is the `plate_port.webp` path |
| Expected | Today renders the postcard in the taped frame | A capture per skin in `D:\projects\tripplanner\client\docs\look-lock\`, named `today-artwork-<skin>.png` |
| Edge | Every skin | The `JournalPhoto` bounding rectangle in each capture matches the pre-change capture to the pixel (**Brief 06 K4**). Compare with the same measurement the look-lock matrix already uses; artwork changes the picture, never the geometry |
| Edge | Word count at rest | At or under 40 app words, unchanged — `word_budget_check.py` already proves it |
| Error | The stamp text over the image | `contrast_check.py` reports `penRed on scrim` at or above `BODY_FLOOR` on all five skins |
| Boundary | The scrim Rectangle | `opacity === 1.0`, and it fills the stamp bounds |

---

## 15. Gate changes

### `D:\projects\tripplanner\tools\verify.ps1`

1. Add a `tools/sync-artwork-styles.mjs` call beside the entry and cash sync calls. Copy the
   fail-closed shape of the cash call exactly.
2. Append these seven paths to the explicit `ArgumentList`, in this order:
   - `tests/artwork/style_pack.test.js`
   - `tests/artwork/catalog.test.js`
   - `tests/artwork/prompt.test.js`
   - `tests/artwork/integration_hooks.test.js`
   - `tests/artwork/integration_request.test.js`
   - `tests/artwork/worker_queue.test.js`
   - `tests/artwork/worker_lease.test.js`
   - `tests/artwork/worker_helpers.test.js`
   - `tests/artwork/convert.test.js`
   - `tests/artwork/provider.test.js`
   - `tests/artwork/export.test.js`
3. Update the synopsis to Briefs 01–08.
4. The collection count moves 31 → 32 and the migration count moves 9 → 10. Both are counted, not
   written; no edit is needed for them. `tools/verify.ps1:56` counts migration **files**, and the
   audit counts live collections, so there is no constant to change.
5. The open-API-rule audit covers `artworks` with no change. The rules come from the `RULES` map.
6. Keep the file ASCII only. Never switch it to a glob.

### `D:\projects\tripplanner\client\tools\verify-ui.ps1`

1. Keep every no-network grep exactly as it is. The worker and the tools live outside `client\`.
2. Add a manifest check. Every `artworkKey` in
   `D:\projects\tripplanner\client\fixtures\escape_day6.json` resolves to a manifest entry, every
   entry names a file that exists on disk, and every sha256 matches the file. Print
   `PASS manifest`.
3. Add an orphan check. `D:\projects\tripplanner\client\assets\artwork\` holds no file the
   manifest does not name. Print `PASS artwork-orphans`.
4. Extend `D:\projects\tripplanner\client\tools\contrast_check.py`. Add the pair
   `("penRed on scrim", "penRed", "scrim", BODY_FLOOR)` to `SKIN_PAIRS`. The gate then measures
   the stamp against the scrim, not against the photograph.
5. Keep `D:\projects\tripplanner\client\tools\word_budget_check.py` unchanged. Artwork adds no
   string.
6. Keep the file ASCII only.

---

## 16. Definition of done

**Done means:**

- Both gates print PASS. The server gate reads `migrations 10/10  collections 32/32 ruled`
  (`9/9` and `31/31` if Brief 07 has not landed — §3.1).
- Server coverage is at or above 99% lines and 95% branches, measured, not estimated.
- Client coverage is at or above 99% lines.
- All seven artwork test files sit in the explicit `ArgumentList`.
- Every seam in §14 has expected, edge, and error or boundary cases. All three.
- Today paints a generated Halifax postcard in all five skins.
- The three-tier fallback works. No broken image and no stretched image.
- Every published row carries all eight provenance fields.
- `node tools/artwork-reproduce.mjs --id <id>` passes for every published row.
- No Qt Network module. No `http://` and no `:8091` under `D:\projects\tripplanner\client\`.
- No file with a rendered word inside it.
- No prune step exists (**Q11** is unruled).
- No temporary file is left in the repository.

---

## 17. Defaults a ruling can still change

Each row below is a **default**, not a locked decision. Build on it. Kelby may still rule
otherwise, and a ruling changes the build.

| # | Question | The default this brief builds on |
|---|---|---|
| **Q4** | Alternate provider staging | Ship the provider interface. Leave `flux-comfyui` unbuilt and **out of the style pack** — its licence is non-commercial and fails `LICENSE_ALLOWED` (§8). `getProvider("flux-comfyui")` returns a named error. Building it starts with a licence purchase |
| **Q5** | Coverage before the ship sails | Trip days first. Occasions follow in Stage 4, and Stage 4 starts when Stage 3 passes |
| **Q6** | Per-skin variants | One image plus the scrim. No per-skin variants |
| **Q9** | Approval surface | A command line. No review page in this brief |
| **Q10** | Occasion image reuse | One image per occasion `kind`, not per occasion |
| **Q11** | Retention after a trip ends | **No pruning.** Kelby has not ruled. This brief designs no prune step. The phone keeps every downloaded image for every trip. A ruling unblocks the deferred work: a trip-ended state the client can read, and a prune step that runs on it |

Questions Q1, Q2, Q3, Q7 and Q8 are **decided**. Do not re-ask them. Their rulings are locked in
the design and transcribed above.

---

## 18. Risks and mitigations

| # | Risk | Mitigation |
|---|---|---|
| 1 | The inline T1 strings in migration 010 drift from the ones in `002`, so `artworks` silently loses a guard | `catalog.test.js` asserts the five strings on `artworks` equal the five on `days`, character for character. The gate's open-rule audit is a second net |
| 2 | Migration `002` is already applied on production, so any edit to its body never runs there | This brief does not touch `002` (§6.1). That is why the factory extraction is withdrawn |
| 3 | The three ComfyUI network wrappers cannot run under the gate, so they drag coverage below 99% | They live alone in `comfy-http.mjs` and are named in `--test-coverage-exclude` (§10.3). Every decision sits in a pure, covered function. If the floor still breaks, name the exact lines and report the number; never round up and never widen the exclude |
| 4 | The command-line tools raise the loaded-file count and drag the coverage average down | Each tool exports its pure core. The tests call the core, not a shell. No tool holds logic that no test reaches |
| 5 | A diffusion model writes text into an image despite the negative prompt | Kelby sees every image before it ships (**K11**). The review command is the control, not the prompt |
| 6 | The style LoRA or the checkpoint has a licence that forbids the use | `validatePack` checks the `license` **value** against `LICENSE_ALLOWED`, rejects a `<placeholder>`, and fails the pack. `FLUX.1-dev non-commercial` does not pass (§8) |
| 15 | `places` artwork is requested against an unscoped T5 row, so the scope check reads nothing | `places` is not an artwork subject (§7). Ports reach the traveler through scoped `days` rows. `catalog.test.js` fails any key whose collection has no `scope` field |
| 16 | The scrim measures one colour in the gate and shows another on screen | The token is opaque and its Rectangle carries `opacity: 1.0` (§12). The five per-skin values clear `BODY_FLOOR` before the QML lands |
| 17 | Brief 07 and Brief 08 both edit `tools/verify.ps1` and one clobbers the other | §3.1 names every shared region. Read the whole file, then count the test files in the gate output |
| 7 | ComfyUI on dad2023 is down or slow, so Stage 3 stalls | The worker is a separate stage. Stages 1, 2 and 4 do not need ComfyUI up. The fake provider covers every worker path |
| 8 | The bundle grows and the application binary grows with it | About 20 ports at about 300 KB as WebP is about 8 MB, for one trip. Stage 5 moves it out of the binary. That figure describes one trip, not the application |
| 9 | Qt cannot read WebP on the target platform, so every postcard is blank | `tst_fixture_trip.cpp` asserts `QImageReader::supportedImageFormats()` contains `webp`. The test fails the gate before a device ever sees it |
| 10 | A stale file ships under a reused name | Content-hash file names (**K18**), plus the orphan check in the client gate |
| 11 | The worker credential on dad2023 leaks | A dedicated service user with editor rights only, over Tailscale, from the existing secrets path. Never commit it |
| 12 | Two workers race for one row | The row lease (**K12**). One worker runs in v1, in the spirit of **Brief 05 K21** |
| 13 | The pack or the table moves under a published image | `artwork-reproduce.mjs` compares the rebuilt hash to the stored one and exits nonzero on a mismatch |
| 14 | The fixture's `artworkKey` and the exported bundle drift apart | The client gate's manifest check fails the build |

---

## 19. Ask Kelby before you

- Add a second collection, for example `artwork_jobs`.
- Use a photograph as an image input, for any subject.
- Send any subject fact to a vendor outside dad2023.
- Add a field to the `facts` allow list in `ARTWORK_OF`.
- Automate the approval step, for any reason.
- Design a prune step (**Q11** is unruled).
- Start the Brief 06b downloader inside this brief.
- Change the manifest shape.
- Spend money on a model, a LoRA, or a hosted endpoint.
- Render an image on SERVER-2019.

---

## 20. Working alongside others

1. Run `git status` and both gates before you start. Do not build on a red gate.
2. Keep the stage order: pack and library → collection and lifecycle → worker and providers →
   batch.
3. Commit in small, described steps. Write every path in full.
4. Keep the server gate and the client gate separate. Do not fold artwork checks into the wrong
   one.
5. Leave both gates green when you stop.

The gate is the contract between whoever is working. Leave it green.

---

## 21. Quick path map

| Path | Role |
|---|---|
| `D:\projects\tripplanner\docs\design-brief-08-artwork.md` | The locked design, **K1–K20** |
| `D:\projects\tripplanner\docs\build-brief-08-artwork.md` | This work order |
| `D:\projects\tripplanner\docs\build-brief-07-packing-recommender.md` | Packing; owns migration 009 and shares three files with this brief. See §3.1 |
| `D:\projects\tripplanner\pb\pb_migrations\003_reminders.js` | The `new Collection` pattern migration 010 copies |
| `D:\projects\tripplanner\pb\pb_migrations\006_unique_concern_key.js` | The partial unique index pattern |
| `D:\projects\tripplanner\CLAUDE.md` | TDD, coverage floor, gates, the PowerShell wrapper |
| `D:\projects\tripplanner\docs\product-spec.md` §7.5, §8 | Artwork and generation. §14.3 ("Generative try-on cannot run on the server") carries the P2000 ruling only |
| `D:\projects\tripplanner\docs\access-control-contract.md` | T1–T5 templates |
| `D:\projects\tripplanner\pb\pb_migrations\002_collections.js` | The `define()` factory and the `RULES` map |
| `D:\projects\tripplanner\pb\pb_hooks\catalog.js` | `PARENT_OF`, `AFTER_WRITE`, and the new `ARTWORK_OF` |
| `D:\projects\tripplanner\pb\pb_hooks\scope_lib.js` | `AFTER_WRITE_IMPL` and the scope checks |
| `D:\projects\tripplanner\tools\sync-cash-defaults.mjs` | The pack-twin gate this brief copies |
| `D:\projects\tripplanner\client\docs\concepts\README.md` §E | **The style authority.** Concept E tokens and measured ratios |
| `D:\projects\tripplanner\client\qml\components\JournalPhoto.qml` | The static hero this brief replaces, line 21. Also the card frame (13), the tape (47, 56) and the stamp (64) |
| `D:\projects\tripplanner\client\src\TodayViewModel.h` | Where `heroSource` lands |
| `D:\projects\tripplanner\client\fixtures\escape_day6.json` | Where `artworkKey` and `dayKind` land |
| `D:\projects\tripplanner\client\tests\CMakeLists.txt` | How a client test binary is registered |
| `D:\projects\tripplanner\tools\verify.ps1` | Server gate; explicit test list, ASCII only |
| `D:\projects\tripplanner\client\tools\verify-ui.ps1` | Client gate; the no-network greps |
| `Z:\Dad\Coding\TripPlanner\pb\` | Production instance — untouched by this brief |

---

## 22. Gaps found in the design brief

Each item below is a gap or a contradiction in
`D:\projects\tripplanner\docs\design-brief-08-artwork.md`. This brief implements the design as
written and records the gap here. None of them blocks Stage 1.

1. **The hero path is stale.** The design names `client\qml\screens\TodayScreen.qml` line 110 and
   `hero-sea.jpg`. Commit `1fba0d8` retargeted the client to Jill's mockups. The hero now sits in
   `D:\projects\tripplanner\client\qml\components\JournalPhoto.qml` line 21. This brief binds
   there.
2. **The scrim has the wrong target.** **K20** puts a scrim under "any text over an image", and
   the design names the caption. `Today.postcardCaption` sits on the polaroid frame, below the
   image. The only text over the photograph is the passport stamp. This brief puts the scrim
   behind the stamp and measures `penRed` against it.
3. **The fixture day does not match the design's example key.** The design writes
   `day6-halifax`. `D:\projects\tripplanner\client\fixtures\escape_day6.json` carries
   `dayNumber: 4` and `portTitle: "Halifax, Canada"`. The file name says day 6 and the content
   says day 4. This brief uses `day4-halifax`.
4. **The fixture carries no day kind.** **K19** tier 2 selects a generic plate by day kind, and
   no such field exists. This brief adds `dayKind` to the fixture, to `TripData` and to
   `FixtureTrip`.
5. **The new migration cannot reach `define()`.** The factory and the `RULES` map live inside the
   `migrate()` closure of `002_collections.js`. The design says the migration calls `define()` but
   never says how it reaches it. This brief declares the five T1 strings inline, the way
   `003_reminders.js:88` already does, and pins them with a characterization test (§6.1). An
   earlier draft extracted the factory into a hook module; that plan is withdrawn, because no
   migration in the tree requires anything and `002` is live on production.
6. **The assembly template is undefined.** The design fixes determinism and `prompt_version` but
   never fixes the wording or the order. Two agents would produce two different `prompt_version`
   1 strings. This brief fixes the template in §9.2 and pins the exact Halifax output.
7. **The status-transition rules have no home.** The design forbids logic in `artwork.pb.js` and
   lists no transition function in the prompt library. This brief adds `nextStatusAllowed` and
   `provenanceComplete` to `artwork_prompt_lib.js`, so the hook stays thin and the rules stay
   testable.
8. **Three tools have no seam.** `artwork-request.mjs`, `artwork-review.mjs` and
   `artwork-reproduce.mjs` appear in the design's tool table but in no seam of its test plan.
   The 99% floor still applies to them. This brief places the request and review cores in
   `integration.test.js` and the `reproduceCheck` core in `prompt.test.js`.
9. **The WebP plugin claim does not match the tree.**
   `D:\projects\tripplanner\client\CMakeLists.txt` links no JPEG image plugin today, so there is
   nothing to link WebP "alongside". On a shared Qt 6.8 build both plugins load from the Qt
   install. This brief pins the capability with a test instead of a link line.
10. **The occasion-image current state is stale.** The design says the fixture names
    `occ_sete.png` and that three of five occasions share one plate. The current fixture names no
    image file on any occasion. Occasion images do not exist in the client today.
11. **The style pack's `curated` example points at a subject the fixture does not hold.** The
    design seeds `days:portugal/ponta-delgada`. The fixture day is Halifax. This brief ships an
    empty `curated` table and lets Kelby add the first entry when he wants one.
12. **`places` cannot be an artwork subject as the design assumes.** `places` is T5 with
    `{ scoped: false }` (`D:\projects\tripplanner\pb\pb_migrations\002_collections.js:199`), so a
    `places` row has no `scope` field and `assertArtworkSubjectScope` has nothing to compare.
    This brief drops `places` from `ARTWORK_OF` for good: every port the traveler sees arrives
    through a scoped `days` row (§7).
13. **The design's Scope C access case contradicts T1.** The design expects a Scope C member to
    list Scope A artwork. T1 `listRule` reads on membership
    (`pb/pb_migrations/002_collections.js:21`), so only a Scope A member lists a Scope A row. This
    brief tests a user who belongs to both scopes, and tests that a C-only member sees nothing.
14. **The design's migration number collides with Brief 07.** Both claimed `009` and collection
    31. Packing is ahead in the queue, so artwork is `010` and 32 (§3.1).

---

*End of Build Brief 08.*
