# TripPlanner — Access Control Contract

**Status:** Draft 1, 2026-08-11. Amended 2026-08-15. Fully ruled 2026-08-15
**Governs:** the PocketBase schema and every collection API rule
**Depends on:** `product-spec.md` §2 (scopes), §3 (data model), §14.7 (PocketBase risk)

**This document holds no open item.** Every rule here is decided. A reader who needs an answer
finds it in the section that owns the subject. Nothing waits for a later pass.

This document is the authority on who can read and write each row. The schema serves this
document, not the reverse. A collection that this document does not cover must not ship.

**Amendment, 2026-08-15.** This contract admits two templates and four collections. The
templates are T6 (conflict) and T7 (own row, server create). The collections are `invites`,
`published_media`, `backup_targets`, and `album_exclusions`. `devices` moves from T4 to T7,
and `conflicts` moves from T1 to T6. Section 7.5 names the five routes that read or write with
server privilege. Sections 4, 7.5, 9, and 11 carry the change.

**The four collections and the two template moves landed with migration `020_phase1_schema.js`,
in the tree on 2026-09-03 (TDD Phase 1 steps 1.4, 1.6, 1.7, 1.10, 1.11, 1.12).** They sit in §5
now, and the former §11 that held them until the migration existed is deleted, because a row
lives in one section and never in both. The migration number is `020`, not `012`: Brief 12 took
`013` and the numbers ran on. `020` is tree-only; applying it to `:8091` is Kelby's.

**Second amendment, 2026-08-15.** Five carried-over decisions are now ruled. Section 7.1 records
the shipped `users` rule. Section 5.2 rules Scope A as the trip gate. Section 7.4 records the
file-token verdict. Section 7.6 rules deleted-member data. Section 7.7 rules credential custody.
Section 9 gains assertions 18 to 24. The former section 11 is deleted, because it held the five
items and a list of items for later is a list of items nobody reads.

**Person search, 2026-08-15.** The `users` row gains `enrollment_photos`, `face_signature`, and
`face_signature_model`. Sections 5 and 7.1 carry the fields and the audience rule. No new API
rule is needed, because the shipped `users` rules already answer both questions.

---

## 1. Why this document exists

PocketBase enforces access with one filter expression per operation per collection. The
expression must answer one question: **how does this row reach a scope the requesting user
belongs to?**

A field list does not answer that. Two collections with identical fields can need different
rules. So the rules get their own contract, written before the schema.

Spec §14.7 calls this the highest-risk detail in the project. One wrong expression exposes a
private scope to another traveler, permanently, with no error message.

---

## 2. The one shape

**Every collection carries a direct `scope` relation. Every rule is one hop.**

```
record.scope → scopes.members.id ?= @request.auth.id
```

PocketBase 0.39 evaluates the older prose form `members ?= @request.auth.id` as zero rows. The older prose form matches nothing. Live rules use `.id ?=`.

No rule traverses two relations. No rule reaches a scope through a parent record.

### Why not traverse

`Outfit → Occasion → Day → Trip` is the natural parentage. Writing that chain into a rule
fails three ways:

1. **Cost.** Each hop is a join, on every row, on every list request. Offline sync pulls
   large pages.
2. **Fragility.** A schema change three levels up silently changes who can read a row.
3. **Re-parenting.** Move an occasion to another day and the row's visibility changes with
   no write to the row.

The `scope` field is denormalized on purpose. Section 6 makes it truthful.

---

## 3. Membership sets

`scopes` carries three relation-multiple fields pointing at `users`:

| Field | Meaning | Grants |
|---|---|---|
| `members` | everyone in the scope | read |
| `editors` | may change scope data | read, create, update, delete |
| `owners` | may change the scope itself | membership, module enablement |

**Invariant:** `owners ⊆ editors ⊆ members`. A hook enforces it on write. A hook also
refuses to remove the last owner.

### Why three sets and not a join table with a role field

A join table is the textbook answer. It breaks here.

PocketBase evaluates a multi-relation condition with `?=` as "any related row matches". Two
`?=` conditions in one expression may match **two different rows**. So this rule is wrong:

```
scope.members_via_scope.user ?= @request.auth.id &&
scope.members_via_scope.role ?= "editor"
```

It passes when Jill is a `viewer` and Clint is an `editor`. Jill gets write access. The
expression looks correct and the bug is invisible until someone edits someone else's data.

Three sets remove the failure mode. Each rule tests one field of one record. There is no
second row to match.

The `contributor` role from spec §2.4 becomes a per-row test instead of a set:
`scope.members.id ?= @request.auth.id && created_by = @request.auth.id`.

---

## 4. Rule templates

Nine shapes cover every collection. Each collection in §5 names one.

**T1 — Scope read, editor write.** The default.

```
listRule   = @request.auth.id != "" && scope.members.id ?= @request.auth.id
viewRule   = @request.auth.id != "" && scope.members.id ?= @request.auth.id
createRule = @request.auth.id != "" && scope.editors.id ?= @request.auth.id
updateRule = @request.auth.id != "" && scope.editors.id ?= @request.auth.id
deleteRule = @request.auth.id != "" && scope.editors.id ?= @request.auth.id
```

**T2 — Scope read, author write.** Contributions others may see but not alter.

```
listRule   = @request.auth.id != "" && scope.members.id ?= @request.auth.id
viewRule   = @request.auth.id != "" && scope.members.id ?= @request.auth.id
createRule = @request.auth.id != "" && scope.members.id ?= @request.auth.id
updateRule = @request.auth.id != "" && scope.members.id ?= @request.auth.id && created_by = @request.auth.id
deleteRule = @request.auth.id != "" && scope.members.id ?= @request.auth.id && created_by = @request.auth.id
```

**T3 — Scope read, owner write.** Rules the scope owner authors and members obey.

```
listRule   = @request.auth.id != "" && scope.members.id ?= @request.auth.id
viewRule   = @request.auth.id != "" && scope.members.id ?= @request.auth.id
createRule = @request.auth.id != "" && scope.owners.id ?= @request.auth.id
updateRule = @request.auth.id != "" && scope.owners.id ?= @request.auth.id
deleteRule = @request.auth.id != "" && scope.owners.id ?= @request.auth.id
```

**T3O — Owner only.** Destination credentials and references only a scope owner may read or write.

```
listRule   = @request.auth.id != "" && scope.owners.id ?= @request.auth.id
viewRule   = @request.auth.id != "" && scope.owners.id ?= @request.auth.id
createRule = @request.auth.id != "" && scope.owners.id ?= @request.auth.id
updateRule = @request.auth.id != "" && scope.owners.id ?= @request.auth.id
deleteRule = @request.auth.id != "" && scope.owners.id ?= @request.auth.id
```

**T4 — Author only.** The row is invisible to the rest of the scope until the author
promotes it. Sensitive media before consent lands here.

```
listRule   = @request.auth.id != "" && created_by = @request.auth.id
viewRule   = @request.auth.id != "" && created_by = @request.auth.id
createRule = @request.auth.id != "" && scope.members.id ?= @request.auth.id
updateRule = @request.auth.id != "" && created_by = @request.auth.id
deleteRule = @request.auth.id != "" && created_by = @request.auth.id
```

**T5 — Server only.** No client access at any level. All five rules are `null` (locked).
Written by server hooks and by the enrichment worker with an admin token.

```
listRule = viewRule = createRule = updateRule = deleteRule = null
```

**T6 — Conflict.** Several travelers read one conflict record. The participants read it, and
the scope owners read it.

```
listRule   = @request.auth.id != "" && scope.members.id ?= @request.auth.id && (participants.id ?= @request.auth.id || scope.owners.id ?= @request.auth.id)
viewRule   = @request.auth.id != "" && scope.members.id ?= @request.auth.id && (participants.id ?= @request.auth.id || scope.owners.id ?= @request.auth.id)
createRule = null
updateRule = @request.auth.id != "" && scope.members.id ?= @request.auth.id && (participants.id ?= @request.auth.id || scope.owners.id ?= @request.auth.id)
deleteRule = null
```

The `scope.members` conjunct is not redundant. Without it, a person the owner removes from a
scope keeps a `participants` entry on every past conflict of that scope. That person then
reads the scope's conflict history after the removal. Invariant I1 forbids that. The
membership test closes the path. The conjunct stays on `updateRule` for the same reason.

**`createRule` is `null`.** The server merge route creates a conflict record. No client
creates one directly.

**`updateRule` repeats the read rule.** A participant records their choice on the record. A
scope owner may decide the conflict.

**`deleteRule` is `null`.** A conflict record is never deleted. Spec §13.2 forbids
last-write-wins and requires a record that preserves every version. A delete path would
defeat the purpose of the collection.

**T7 — Own row, server create.** A device row belongs to one user.

```
listRule   = @request.auth.id != "" && user = @request.auth.id
viewRule   = @request.auth.id != "" && user = @request.auth.id
createRule = null
updateRule = @request.auth.id != "" && user = @request.auth.id
deleteRule = @request.auth.id != "" && user = @request.auth.id
```

**`createRule` is `null` on purpose. It is not an oversight.** A new device holds no auth
token yet, so no rule can admit its create request. Every rule form fails closed for a caller
with no identity. A server route creates the row with server privilege instead. See §7.5.

**T8 — Asset rows.** Members read `artworks` and `captions`. Editors create, update, and
delete, the same as T1. A scoped asset worker named in `asset_workers` (`aw_s`, binding both
`user` and `scope` on the same row per migration `026`) may read and update a row that
already exists in an assigned scope. It may not create one and it may not delete one. The
phone creates the request; the worker fills it in.

```
listRule   = @request.auth.id != "" && (scope.members.id ?= @request.auth.id || @collection.asset_workers:aw_s.user ?= @request.auth.id) && (scope.members.id ?= @request.auth.id || @collection.asset_workers:aw_s.scope ?= scope)
viewRule   = @request.auth.id != "" && (scope.members.id ?= @request.auth.id || @collection.asset_workers:aw_s.user ?= @request.auth.id) && (scope.members.id ?= @request.auth.id || @collection.asset_workers:aw_s.scope ?= scope)
createRule = @request.auth.id != "" && scope.editors.id ?= @request.auth.id
updateRule = @request.auth.id != "" && (scope.editors.id ?= @request.auth.id || @collection.asset_workers:aw_s.user ?= @request.auth.id) && (scope.editors.id ?= @request.auth.id || @collection.asset_workers:aw_s.scope ?= scope)
deleteRule = @request.auth.id != "" && scope.editors.id ?= @request.auth.id
```

**T8R — Asset context.** `trips`, `days`, and `occasions`. Members still read every row,
because membership is an alternative in every conjunct. Editors still write, the same as T1.
The worker reads a row only when `asset_workers` (`aw_s`) assigns it to that scope AND that
scope already holds an artwork or a caption, and it cannot write the trip.

```
listRule   = @request.auth.id != "" && (scope.members.id ?= @request.auth.id || @collection.asset_workers:aw_s.user ?= @request.auth.id) && (scope.members.id ?= @request.auth.id || @collection.asset_workers:aw_s.scope ?= scope) && (scope.members.id ?= @request.auth.id || @collection.artworks.scope ?= scope || @collection.captions.scope ?= scope)
viewRule   = @request.auth.id != "" && (scope.members.id ?= @request.auth.id || @collection.asset_workers:aw_s.user ?= @request.auth.id) && (scope.members.id ?= @request.auth.id || @collection.asset_workers:aw_s.scope ?= scope) && (scope.members.id ?= @request.auth.id || @collection.artworks.scope ?= scope || @collection.captions.scope ?= scope)
createRule = @request.auth.id != "" && scope.editors.id ?= @request.auth.id
updateRule = @request.auth.id != "" && scope.editors.id ?= @request.auth.id
deleteRule = @request.auth.id != "" && scope.editors.id ?= @request.auth.id
```

---

## 5. Collection inventory

Every collection in spec §3, plus the ones the rules themselves need. **Any collection
absent from this table must not ship.**

**Section 5 records the shipped schema, and only the shipped schema.** Each row names the
collection a migration in `D:\projects\tripplanner\host\pb_migrations\` creates, and the template
that migration applies. Assertion 1 of §9 compares this table to the live server on every
schema change, so a row that names a collection nobody built fails the gate.

### Access spine

| Collection | Template | Notes |
|---|---|---|
| `users` | auth | PocketBase auth collection. `listRule` and `viewRule` limited to self plus `visible_peers`; see §7.1. Person search adds `enrollment_photos` (file, images only, five maximum), `face_signature` (JSON under 4 KB, up to five 128-float face embeddings), and `face_signature_model` (text, the model name) |
| `scopes` | special | See §5.1 |
| `devices` | T7 | Keys on `user`. Migration `020` moved the row off T4, which keyed `created_by`. See §5.0 and §7.5 |
| `invites` | T5 | Server-only, unscoped. Fields `code`, `user`, `home_scope`, `granted_scopes`, `redeemed`, `redeemed_on`, `created_by`. A code never expires and is single use. No client ever lists it. See §7.5 |
| `asset_workers` | T5 | Server-only list of scoped asset worker bindings (`user` plus optional `scope`, uniquely indexed on `(user, scope)`). Migrations `024` and `026`. T8 and T8R correlate on alias `aw_s`; unassigned rows fail closed. No client lists it |

#### 5.0 Why `devices` moved from T4 to T7

T4 keys on `created_by`, so a device the owner registers for another traveler stayed invisible
to that traveler and that traveler could not revoke it. T7 keys on `user`, and `createRule` is
`null` because a new device holds no token: `POST /api/tp/register` is the only writer (§7.5).

#### 5.1 `scopes` rules

```
listRule   = @request.auth.id != "" && members.id ?= @request.auth.id
viewRule   = @request.auth.id != "" && members.id ?= @request.auth.id
createRule = @request.auth.id != ""
updateRule = @request.auth.id != "" && owners.id ?= @request.auth.id
deleteRule = @request.auth.id != "" && owners.id ?= @request.auth.id
```

`createRule` is open to any authenticated user. A hook forces the creator into all three
sets. Without the hook a user can create a scope they do not belong to.

**`enabled_modules` never leaves the server as a full list.** Scope C must not learn that
Scope B runs a module Scope C does not have. Since a member of C cannot read the B record at
all, the field is safe by construction — but only while nothing aggregates module usage
across scopes. Do not build such an aggregate.

### Trip structure

| Collection | Template | Notes |
|---|---|---|
| `trips` | T8R | See §5.2 — a trip is multi-scope. Migration `024` adds a worker read and no worker write |
| `segments` | T1 | |
| `days` | T8R | Brief 12: seven optional call-time fields (`arrival`, `gangway_open`, `all_aboard`, `tender`, `tender_out_min`, `tender_back_min`, `gangway_queue_min`). AFTER_WRITE: field shape only - no pair is required, so an editor may save one bound (K19). Migration `024` moves the read to T8R. Members still read. Editors still write. The worker reads a day only when its scope already holds an artwork or a caption |
| `places` | T5 | Server-only. All five rules are null and they stay null. The client never syncs `places`. A device label comes from the activity text or the occasion text. Place detail reaches the client only through the §7.2 route |
| `occasions` | T8R | Brief 05: optional `label`. AFTER_WRITE: day exists; scope matches day. Migration `024`: same read narrowing as `days` |
| `activities` | T1 | Brief 05: optional `name`. AFTER_WRITE: occasion exists; scope matches occasion |

#### 5.2 Trips are the one shared object

Four travelers sail one ship. The itinerary is not private, but `trips` still carries a
single `scope` field, and that scope is the trip-wide one (Scope A). Personal rows point at
personal scopes and reference the trip by id.

**Consequence:** a member of Scope B who is not in Scope A cannot read the trip row. That is
correct and it must be handled in the UI, not by loosening the rule. Scope A membership is
what makes a trip visible.

**Ruling, 2026-08-15, narrowed 2026-11-03 and 2026-12-23.** Scope A membership is the trip gate. No
traveler reads the itinerary without it. Migrations `024` and `026` move `trips` to T8R. A member
still reads every trip in their scopes, because membership satisfies every conjunct. The
asset worker is the extra reader, and only in an assigned scope (`aw_s`) that already holds an
artwork or a caption. The worker cannot create, update, or delete a trip.

```
listRule = @request.auth.id != "" && (scope.members.id ?= @request.auth.id || @collection.asset_workers:aw_s.user ?= @request.auth.id) && (scope.members.id ?= @request.auth.id || @collection.asset_workers:aw_s.scope ?= scope) && (scope.members.id ?= @request.auth.id || @collection.artworks.scope ?= scope || @collection.captions.scope ?= scope)
viewRule = @request.auth.id != "" && (scope.members.id ?= @request.auth.id || @collection.asset_workers:aw_s.user ?= @request.auth.id) && (scope.members.id ?= @request.auth.id || @collection.asset_workers:aw_s.scope ?= scope) && (scope.members.id ?= @request.auth.id || @collection.artworks.scope ?= scope || @collection.captions.scope ?= scope)
```

Three facts settle it. `product-spec.md` §2.1 puts all four travelers in Scope A. §2.2 states
that a user's view of a trip is the union of the scopes they belong to. The reference-trip
fixture at `D:\projects\tripplanner\host\tests\fixtures\reference-trip.js:75-78` gives Scope A all
four members, all four editors, and Kelby as the owner.

**The owner grants Scope A at invite mint.** Section 7.5 puts membership on the `scopes` record
at mint time, so a new traveler holds Scope A before the first sync. One grant, one place to
audit.

**A client that reads no trip row shows an empty state.** The text names the fix: ask the trip
owner for Scope A. The client never widens a rule. The client never reads the trip through a
second scope. Invariant I5 makes the empty state the correct result, not a defect.

**Rejected alternative:** making `trips` readable by any user in any scope carrying the same
`trip_id`. That is a two-hop rule and it re-admits the traversal problems in §2.

### Travelers and personal data

| Collection | Template | Notes |
|---|---|---|
| `travelers` | T1 | Sizes and dietary needs. Scope decides who sees them. Field `nationality` (Brief 03) |
| `documents` | T2 | Passports. Usually a personal scope. See §7.3. Fields include `watch_rule`, `last_confirmed_on` (Brief 02); `issued_on`, `issuing_country` (Brief 03) |
| `med_plans` | T2 | See §7.3 |
| `tasks` | T1 | Reminder engine rows. Fields include `source` (`trip`/`watch`/`entry`), `concern_key`, `fire_date`, `buffer_days`, `state` (engine of record; `status` is derived), `last_sent_at` (delivery backoff) (Brief 02); `authority`, `pack_version`, `detail` (Brief 03) |
| `push_tokens` | T4 | FCM registration; one row per device per user. Author only |
| `notice_log` | T4 | Delivery attempts for a task to a device. Author only |

### Money

| Collection | Template | Notes |
|---|---|---|
| `expenses` | T2 | Anyone in the scope records one; only the recorder edits it. Brief 04: optional `payment_method` (`cash`/`card`/`other`), optional `country` (for cash recon) |
| `cash_plans` | T1 | Brief 04: `party_size`, `lines`, `guidance`, `pack_version`, `status`, `user_edited`, `actual_amount`, `notes`. Escape production plans on couple Scope B — not trip Scope A |

### Wardrobe

| Collection | Template | Notes |
|---|---|---|
| `items` | T1 | |
| `outfits` | T1 | Brief 05: **not** in PARENT_OF. Client supplies scope (private B/D/E). May relate to a Scope A occasion. AFTER_WRITE: occasion must exist; scopes may differ |
| `packing_plans` | T1 | Brief 07: grain `(trip, scope, traveler)`. Escape Scope B. **Not** in PARENT_OF. AFTER_WRITE: `assertPackingPlanRefsExist` — trip exists, traveler exists, and `traveler.user` is a member of the plan scope. Trip may stay on Scope A. |
| `attribute_packs` | T3 | Owner authors the quotas. See §8 |
| `quota_targets` | T3 | See §8 |

### Journal

| Collection | Template | Notes |
|---|---|---|
| `memories` | T4 | Author-only. Live rules stay T4. Promotion as specified in §7.4 cannot work on a single T4 collection: a copy in a shared scope is still author-only. Album rows are T1, so a member can list `album_media` and then fail to read the memory file. Migration `020` resolves this with `published_media` |
| `published_media` | T1 | The published surface of the media plane. Carries `source_memory`, `day`, `kind`, `media`, `caption`, `captured_at`, `ship_time`. Approval writes the copy here, so members of the target scope read it. `memories` stays T4. TDD-01 §6.8.3 |
| `album_exclusions` | T3 | Fields `album`, `memory`, `reason`. Render subtracts these rows server-side, never on the client. Exclusion is reversible; revocation is not. The scope owner alone writes it, because an exclusion decides what leaves a scope (I6) and a wrong one is a permanent accident. TDD-01 §6.8.4 |
| `albums` | T1 | |
| `album_media` | T1 | Join. Carries its own `scope`, matching the album |
| `share_proposals` | T4 | Author-only until approved. Brief adds `decided_at`, `published_memory`, `revoked_at`. TDD-01 §6.8.3 |

### Machinery

| Collection | Template | Notes |
|---|---|---|
| `conflicts` | T6 | Narrowed by migration `020` to the participants and the scope owners; T1 showed a contested row to the whole scope. `participants` is denormalized from `versions[].by` by `assertConflictParticipants` (§6, TDD-01 §6.9), because the rule references the field |
| `backup_targets` | T3O | Owner-only (narrowed from T3 by migration `025` so non-owner members cannot read Drive references). One row per scope, held by a unique index on `scope`. A destination is a cloud account, not a file path. Fields `provider` (`google_drive`), `account_id`, `folder_id`, `token_ref` (a reference to the stored OAuth token, never the token), `encrypt`, `key_ref`, `last_run_at`, `last_verified_at`. A scope with no row is reported as unbacked, never defaulted to another person's destination. TDD-01 §6.8.7 |
| `claims` | T5 | Plane 3b. Many source claims on one `(subject_ref, key)` coexist, which is the constraint `facts` must not have. `AFTER_WRITE` `assertSourceLicense` runs on `sources`, not here |
| `ships` | T5 | Plane 3b reference data |
| `decks` | T5 | Plane 3b reference data |
| `cabins` | T5 | Plane 3b reference data |
| `artworks` | T8 | Brief 08: polymorphic subject (`subject_collection` + `subject_id`). Not in PARENT_OF. Client supplies `scope`. AFTER_WRITE `assertArtworkSubjectScope`: `subject_collection` must be an `ARTWORK_OF` key, `role` must be in that entry's `roles`, the subject row must exist, and scopes must be equal. Migration `024`: the asset worker may update an existing row and may not create or delete one |
| `captions` | T8 | Brief 09. Polymorphic subject (`subject_collection` + `subject_id`). Not in `PARENT_OF`. Client / tool supplies `scope`. `AFTER_WRITE` `assertCaptionSubjectScope`. Members read the sentence. Editors write. Migration `024`: the asset worker may update an existing row and may not create or delete one |
| `walks` | T1 | Walk minutes as pipeline output. Polymorphic subject (`subject_collection` + `subject_id`), keyed `(trip, subject_key, role)`. Not in `PARENT_OF`; the engine supplies `scope` from the subject day. `AFTER_WRITE` `assertWalkSubjectScope`. T1, never T5: a derived artifact outside scope would break I6. Members read the minutes. Editors write. |
| `checkins` | T2 | Brief 14: opt-in leave-by group state. A status verb (`still_out`/`heading_back`/`at_pier`/`stopped`) plus an optional COPY of the tap-time slack minutes. No coordinate, route-line, name or ship-time column exists, so a position cannot be stored at all (K5); `REQUEST_BODY` `decideCheckinBody` refuses a position-shaped body key on top of that, as a guard rather than the defence. Append-only: latest `created` per `created_by` wins, and the client issues no PATCH or DELETE. Not in `PARENT_OF` - the client supplies `scope`, so a couple-scope share and a party-scope share are both legal writes. `AFTER_WRITE` `assertCheckinRefs`: `trip` must be the trip its scope belongs to, an optional `day` must sit in that same trip, and the author must be a member of that scope, carry a `travelers` row, and not be the artwork-client service account. Every member of the scope reads every row in it - a tap is consent to that scope. |
| `trip_items` | T1 | TP-18: flight and hotel bookings the phone already wrote locally. Members read; editors write. `traveler_id` is a field (`all` or one named traveler), not a second template. Not in `PARENT_OF` — client supplies `scope`. No share-some subset picker. |
| `device_clocks` | T4 | A device's offset is the owner's business |
| `facts` | T5 | Enrichment output. See §7.2 |
| `sources` | T5 | Licensing (C28): `license`, `license_url`, `attribution`, `retrieved_on`. `AFTER_WRITE` `assertSourceLicense` is the single author of the refusal, so the columns stay optional and there is one message. `license_lib.js` holds `mayStore` / `mayRedistribute` / `attributionFor` |
| `sync_log` | T4 | |
| `taste_profiles` | T4 | Brief 20: personal mobility and preference answers for In Town |
| `intown_interests` | T2 | Brief 20: trip-scoped interest tags for a window |
| `intown_windows` | T1 | Brief 20: a place window spanning one or more port days |
| `intown_options` | T1 | Brief 20: candidate activities inside a window |
| `intown_votes` | T2 | Brief 20: per-author marks on options |
| `intown_itineraries` | T1 | Brief 20: accepted / committed group itinerary receipt |

**Every collection above is shipped schema.** Migration `020_phase1_schema.js` added `invites`,
`published_media`, `album_exclusions`, `backup_targets`, `claims`, `ships`, `decks` and `cabins`,
and moved `devices` to T7 and `conflicts` to T6. `host/pb_hooks/collection_rules.js` holds
`TEMPLATE_OF`, the one table that says which template each collection carries after every
migration; `host/tests/access/collection_rules.test.js` compares this section to it, and
`host/tests/access/rule_freeze.test.js` compares it to the rules a live server actually serves.

---

## 6. The denormalization contract

`scope` is denormalized. Three mechanisms keep it truthful.

**6.1 The client never sets `scope` freely.** A `beforeCreate` hook derives it:

- If the record has a parent in `PARENT_OF` (e.g. `occasion.day`, `activity.occasion`), copy the parent's scope; client scope is ignored.
- Otherwise (non-parent path, e.g. **outfits** after Brief 05, tasks, cash_plans, **packing_plans**, **artworks**) the client supplies `scope`, and the hook verifies the user is a **member** of that scope. API `createRule` still requires **editor** (T1). Both must pass.

A client that sends a scope it does not belong to gets a 403, not a silent write.

**6.2 `scope` is immutable after create.** A `beforeUpdate` hook rejects any change. Moving
a row between scopes is a delete plus a create, so the audit trail is honest and no row
silently changes audience.

**6.3 `created_by` is server-set.** A `beforeCreate` hook overwrites whatever the client
sent. Templates T2 and T4 depend on it entirely.

**Rule of thumb:** if a rule references a field, a hook must own that field.

---

## 7. Cases the templates do not cover

### 7.1 `users` — the co-membership leak

A user must resolve the names of people they share a scope with. A user must not enumerate
every account on the server.

**Ruled and shipped, 2026-08-15 (hardened by migration `026`).** `users` carries a `visible_peers` relation. The rules read
that field and traverse nothing, while `updateRule` blocks self-PATCH of `visible_peers`, `email`, and `verified` (`manageRule` is `null`):

```
listRule   = @request.auth.id != "" && (id = @request.auth.id || @request.auth.visible_peers.id ?= id)
viewRule   = @request.auth.id != "" && (id = @request.auth.id || @request.auth.visible_peers.id ?= id)
createRule = null
updateRule = @request.auth.id != "" && id = @request.auth.id && @request.body.visible_peers:isset = false && @request.body.email:isset = false && @request.body.verified:isset = false
deleteRule = null
```

These are the live `SPINE_RULES.users` rules enforced by `D:\projects\tripplanner\host\pb_migrations\001_access_spine.js` and `D:\projects\tripplanner\host\pb_migrations\026_tripplanner_security_hardening.js`.

**Rejected draft rule.** An earlier draft tested two `?=` conditions on `@collection.scopes`:

```
viewRule = @request.auth.id != "" && (id = @request.auth.id ||
           @collection.scopes.members ?= @request.auth.id && @collection.scopes.members ?= id)
```

That is the two-row pattern §3 warns about. The two `?=` conditions may match two different
scope records, so a user reads the name of a person who shares no scope with them. Invariant
I1 forbids that. The rule is dead and no collection may reuse it.

**Rejected alternative:** a server route that returns peer names. A route is one more surface to
audit, and the rule form already answers the question in one field test.

**The hook owns the field.** The scopes hooks recompute `visible_peers` after a membership
create, update, or delete. The recompute runs in an after-success hook, never in the request
path after `e.next()`. Measured on PocketBase 0.39.5: a throw after `e.next()` in a request hook
is swallowed and the client still sees success; a throw in an after-success hook returns 400.
Membership commits first. `visible_peers` is derived, and it must fail loudly when the hook
cannot read the prior members. A lagging peer list is a failure, not a slow success.

**`createRule` and `deleteRule` are `null` on purpose.** No client creates an account, because
§7.5 gives that job to the register route. No client deletes an account. Section 7.6 rules what
deletion means.

#### The person-search fields

Person search puts three fields on the `users` row. The design is settled.

| Field | Type | Limit |
|---|---|---|
| `enrollment_photos` | file | images only, five maximum |
| `face_signature` | JSON | under 4 KB. Up to five face embeddings of 128 floats each |
| `face_signature_model` | text | the model name. A model change invalidates the signature |

**`visible_peers` is the correct audience for a face signature**, because those are the people
who may already know that the person exists, and the rules above give them nothing more.

**Each traveler's own device writes their own signature.** `users.updateRule` permits self-updates
(`@request.auth.id != "" && id = @request.auth.id`) while blocking `visible_peers`, `email`, and
`verified` mutations, so no new rule is needed and no other traveler can write the field.

**A signature is a person attribute. A face match is a derived artifact.** The two obey
different rules, and the difference decides what may cross a scope boundary.

- **The signature may cross a scope boundary.** It is computed only from the enrollment photos
  attached to the person. Nothing from any scope enters it. A person who holds the signature
  learns nothing about which photos exist in a scope they cannot open.
- **A face match may not cross a scope boundary.** A match names a photo, so it reports that a
  row exists in a scope. Invariant I6 forbids that crossing. Every match runs inside one scope,
  and the result carries that scope with it.

**`face_signature_model` is a gate, not a label.** A search compares two signatures only when
both rows name the same model. Two models produce two coordinate spaces, and a comparison across
them returns a confident wrong answer. Re-enrollment is the one path to a new model.

**Superuser is break-glass for seed and repair, not a second access model.** Superuser
create of scoped rows must name a real `users` id for `created_by` (never a `_superusers`
id). Scope and `created_by` stay immutable after create for superuser as well as for
travelers. Superuser create may place rows in any scope for fixtures; that is intentional
and must not become a client capability.

### 7.2 Reference data — `places`, `facts`, `sources`

Enrichment output is not scoped. It describes Gibraltar, not a traveler.

Do **not** solve this with an open `listRule`. An open list on `facts` lets anyone read the
whole fact store, and `subject_ref` can point at scoped subjects.

Instead: reference data is T5, and the client reads it through a server route that takes the
subject from the caller's scope and returns only matching facts. One route, one place to
audit.

### 7.3 Documents and medication

These usually sit in a personal scope, so T2 already isolates them. But a couple sharing
Scope B legitimately wants both passports visible for entry checks.

That is a scope choice, not a rule choice. The rule stays T2. The UI must state plainly
which scope a document lands in, because the difference between Scope D and Scope B is the
difference between private and shared.

### 7.4 Memories — the promotion path

Spec §10.7 requires default-deny. A photo starts in the photographer's personal scope and
reaches a shared scope only after explicit approval.

`scope` is immutable (§6.2), so promotion **copies**:

1. Capture writes to the personal scope, template T4.
2. On-device screening classifies it. The photo does not leave the phone.
3. Approval creates a **new** `memories` row in the target scope, with `source_memory` set.
4. The original stays. Revoking a share deletes the copy.

The live `memories` collection is T4 only. Rules are per collection, not per row.
A promoted copy in a shared scope stays author-only. Promotion as specified here
cannot work on `memories` alone.

**Resolved by the 2026-08-15 amendment.** Step 3 writes the copy into `published_media`, a
T1 collection (§5, Journal). `memories` stays T4 and stays the default-deny store.

**Trap:** file attachments. A PocketBase file URL carries an access token, and the filename is
guessable in some configurations. A record rule that hides a row is worthless if the file behind
the row answers a direct request.

**Ruling, 2026-08-15. A file token grants no access that the record rules deny.** PocketBase
0.39.5 evaluates the owning record's `viewRule` against the identity inside the file token, so a
T4 file answers the author alone. The verdict is measured, not assumed. Assertion 9 of the
isolation suite proves all three cases against a live server, at
`D:\projects\tripplanner\host\tests\access\isolation.test.js:268-297`:

- An anonymous request for the file URL returns 401, 403, or 404.
- Kelby's valid file token on Jill's T4 memory returns 401, 403, or 404.
- Jill's valid file token on Jill's own memory returns 200.

**The rule this creates:** a scoped file needs no second control. Put the file on the record whose
template already answers the question, and let the record rule decide. Never build a second gate
in front of a file, and never publish a file URL from a T4 row into a shared surface. The
promotion path above copies the record into `published_media`, so the shared copy carries its
own T1 rules and its own file.

Assertion 9 runs on every schema change. A PocketBase upgrade that changes file-token behavior
fails the gate on the day of the upgrade.

### 7.5 The routes that bypass the templates

**A route writes with server privilege, and that bypasses the rule templates by design.** The
templates in §4 answer one question: how does this row reach a scope the caller belongs to? A
caller who holds no token has no scope, so no template can answer it. The route answers it
instead. Every such bypass is named here, and nowhere else.

There are eight, all registered in `host/pb_hooks/routes.pb.js`. That list and this section are
held to each other by `host/tests/schema/hook_entry_shape.test.js`, in both directions: a route
this section does not name fails the gate, and so does a route this section names that nothing
registers. The section said "every such bypass is named here" for two weeks while three of the
four were missing from it, which is what a claim with nothing structural behind it is worth.

**`POST /api/tp/register` is the only path that creates a `devices` row.** The route reads an
`invites` row by `code`, checks `redeemed`, creates the `devices` row, and
stamps `redeemed`. No client create rule opens on `devices` (§4, T7). No client reads
`invites` at all (§5, T5). It is the one route that admits an anonymous caller, because the
device holds no token yet - which is the whole reason T7's `createRule` is null.

**`POST /api/tp/invite` mints an invite and grants membership.** It creates a `users` row when
the email is new, adds that user to `home_scope` and to every `granted_scopes` entry, and writes
the `invites` row. The caller must be authenticated and must OWN every scope the body names,
checked over all of them before anything is created, so a request naming one scope the caller
does not own creates no user, no membership and no invite. This is the "owner grants membership
at mint" path of §7.5 above and §3; there is no second path.

**`GET /api/tp/reference` is the only client read of T5.** T5 publishes no read rule at all
(§5), so a client reaches reference data through this route or not at all. For scoped subjects
(`days`, `occasions`, `activities`, `trips`), the route reads the named subject FIRST, refuses
unless the caller is a member of that subject's scope, and only then answers with the `facts`
whose `subject_ref` matches. For global `currency` subjects (`subject_ref = "currency/USD"`),
any authenticated caller with an active device reads the projected reference rates directly. The
ordering is the point: an open list on `facts` leaks scoped subjects through `subject_ref`.

**`POST /api/tp/sync/push` writes an ordinary row, so it is held to that row's own rule.** The
merge needs the value the writer started from, which a model hook has no request body to read,
so §6.9's three-way merge runs here. No rule template runs on the save the route makes, which
makes the route the only gate there is, so the gate IS the template: `sync_lib.pushConjuncts`
reads the row's `updateRule` (and, for an incoming delete, its `deleteRule`) out of `RULES` and
`routes_lib.mayPush` evaluates it against the caller. Membership alone would be the T1 LIST
rule, and would have handed every scope member the edit and delete rights of a T2 author, a T3
owner, a T4 author and a T7 device owner - which §7.6 ruling 1 denies in so many words. A
collection `TEMPLATE_OF` does not name is refused, and so is any T5 row and any delete of a T6
row. **Before any of that, the route asks whether the collection syncs at all**, and the answer is
the twinned pack `kit/data/sync_collections/packs/` (`sync_lib.isPushable`), which is the same list
the client's own registry reads: three collections sync today, every other one is refused with a
400, and a name in neither of the pack's two lists is refused as well. Without that question the
template gate answered a narrower one - `devices` is T7 and passes its own update rule for its own
owner, so a route with no allow-list let a handset merge into a row that `POST /api/tp/register`
is the only writer of. The envelope's `user_id` is a claim: the route overwrites it with the token's user before
the merge decides anything, because `versions[].by` is what `participants` is derived from.

**`GET /api/tp/sync/pull` reads the twinned synced set back.** The read the push route answers
to: one GET carries every collection the pack declares (`sync_lib.syncedCollections`), each row
gated on its own template's list rule - `sync_lib.pullConjuncts` reads it out of `RULES`, and
`routes_lib.mayPull` evaluates it against the caller the way `mayPush` does. Membership alone
would hand a plain member every T4 author's push token; the template decides, and a collection
`TEMPLATE_OF` does not name, or a T5 collection with no list rule at all, refuses. The route
omits a row whose scope cannot be read (`callerFacts` answers an empty standing, which no rule
satisfies) rather than erroring, because a read that filters is a read that filters. The answer
carries, per row, `uuid`, the server-incremented `rev`, and the row's values read through
`pack_lib.recordValue` - the one reader, so a json column arrives as the value a client sent and
not as the bytes it is stored as. There is no query to narrow it: a pull is everything the
caller may read, and the client keeps only the rows it knows.

**`POST /api/tp/intown/commit` commits an accepted window itinerary into occasions and activities.**
A contributor can vote on options, but only a trip-scope editor may commit an itinerary to the trip
diary (§7.5, K10, K38). The route authenticates the caller, checks active device standing and that the
traveler is an editor of the window's trip scope, verifies and records the receipt in `intown_itineraries`,
and creates the `occasions` and `activities` rows with server privilege.

**`POST /api/tp/ask` answers a port or transit question from sanitized public context and cached facts.**
The route authenticates the caller and active device, refuses any personal media, medical, or private
wardrobe fields, verifies scope membership when a `day` id is supplied, and returns grounded
Simplified-Technical-English guidance from curated packs and `facts` (`source: "cached_facts"`).

**`POST /api/tp/journal/draft` drafts a journal paragraph from sanitized public itinerary context.**
The route authenticates the caller and active device, refuses any personal media, medical, or private
wardrobe fields, verifies scope membership when a `day` id is supplied, and returns a grounded
Simplified-Technical-English draft from day occasions, climate/cash packs, and `facts` (`source: "cached_facts"`).

**A redeemed invite never changes scope membership.** The invite carries `home_scope` and
`granted_scopes` as a record of what the owner already granted. The route does not act on
them. An owner grants membership at mint, on the `scopes` record, the ordinary way (§3, §5.1).
Two paths to membership would give two places to audit, and §8 containment depends on one.

### 7.6 Deleted-member data

Two questions live here. One asks what happens to a row when its author leaves a scope. The
other asks what happens to a row when the account itself goes away. Both are ruled.

**Ruling 1, 2026-08-15. A row stays in its scope when its author leaves the scope.** The row
does not move. The row does not vanish. Membership decides who reads a row, and authorship
decides who edits a T2 or T4 row. The two answers are separate on purpose.

- The scope keeps the expense, the task, the album, and the packing plan. The remaining members
  still need them. A trip loses its shared record if a departure deletes rows.
- The departed user loses read access at once, for every row of that scope. Assertion 10 proves
  it. Section 4 template T6 carries the same conjunct for the same reason.
- A T2 or T4 row keeps its `created_by`, so nobody inherits the edit right. The row becomes
  read-only for the scope, because `created_by` no longer matches any member.
- The scope owner copies the content into a new row when the scope still needs to edit it.
  `scope` is immutable (§6.2), and `created_by` is server-set (§6.3), so a copy is the one
  supported path. This matches the promotion path in §7.4.

**Ruling 2, 2026-08-15. Authorship survives account deletion, because the account cannot be
deleted while it holds authorship.** `users.deleteRule` is `null`, so no client deletes an
account (§7.1). A superuser delete of an authoring user fails. Measured on PocketBase 0.39.5
against these migrations, on 2026-08-15:

```
DELETE /api/collections/users/records/<id>
400 "Failed to delete record. Make sure that the record is not part of a required relation
     reference."
```

The mechanism is the schema. `created_by` is a required relation to `users`, built by `rel()` in
`D:\projects\tripplanner\host\pb_hooks\collection_rules.js:53-62`, and no field anywhere sets
`cascadeDelete`. PocketBase strips a deleted id from every relation that references it. A
required single relation cannot become empty, so the delete fails and the authored rows stay
whole. A user who holds only membership deletes cleanly, because `members`, `editors`, and
`owners` are optional relations; assertion 20 proves that case.

**The supported removal is membership removal, not account deletion.** The owner removes the
person from every scope. The person then reads nothing and edits nothing. Each row keeps a
`created_by` that resolves to a real name, so the audit trail stays readable.

**This ruling is one the owner may reverse.** The alternative is a tombstone user row plus a
`cascadeDelete` audit, which TDD-01 gap C6 already tracks. Ship the closed reading now, because
a cascade deletes rows nobody asked to delete, and no undo exists after it runs.

### 7.7 Credentials that write with server privilege

T5 collections carry five `null` rules, so no session writes them. Server hooks write them
in-process, with no credential at all. A tool writes them from outside, and that tool needs a
credential. This section rules where each credential lives.

**Ruling, 2026-08-15. Two credentials exist, and neither is a long-lived token at rest.**

| Credential | Identity | Holder | Writes |
|---|---|---|---|
| `TP_ADMIN_EMAIL` + `TP_ADMIN_PASSWORD` | a `_superusers` row | Kelby's machine and `SERVER-2019` | seed, migration repair, T5 reference data, export |
| `TP_WORKER_EMAIL` + `TP_WORKER_PASSWORD` | an ordinary `users` row bound to assigned scopes in `asset_workers` | the render host `dad2023` | update `artworks` and `captions` in assigned scopes (T8). Read `trips`, `days`, and `occasions` only in assigned scopes where an asset row already exists (T8R). No creates, no deletes, no trip edits, no user admin |

Three properties follow, and each one is already true in the tree.

1. **The pipeline worker holds no admin credential.** `connectWorker` in
   `D:\projects\tripplanner\host\tools\artwork-cli-bootstrap.mjs` authenticates against the
   `users` collection. The worker is not a scope editor. Migration `024` names it in
   `asset_workers`, and T8 / T8R bind it. A stolen worker password can update artwork and
   caption rows and can read a trip only when that scope already holds one. It cannot edit
   the trip, delete a row, or administer users.
2. **The admin credential is a password, and the token is short-lived and in memory.** Each tool
   run calls `authWithPassword` and discards the token when the process exits. No token file
   exists, so no token file leaks and no token file needs rotation.
3. **The password lives in a gitignored file, not in the repository.**
   `D:\projects\tripplanner\host\tools\secrets.ps1:4-35` reads `TP_ADMIN_EMAIL` and
   `TP_ADMIN_PASSWORD` from the environment first, then from `pb-superuser.secrets.json`.
   `.gitignore` blocks `**/pb-superuser.secrets.json`, `*.secrets.json`, `.env`, and
   `client/tools/artwork.env.ps1`. A tool that cannot find a credential exits with an error. It
   never falls back to an open path.

**Rotation is on demand, not on a clock.** Kelby changes the password in PocketBase and edits the
one secrets file. There is no scheduled rotation, and the contract does not ask for one.

**The reason is design principle D11.** A scheduled rotation, a hardware key store, and a
machine binding all defend one thing: a credential that an attacker already reads off a machine
Kelby owns. That is the adversary side of the line, and TDD-01 §12 D11 excludes it. TDD-01 §6.3
removes worker machine binding on the same grounds. Say so plainly, because §4.1 of TDD-01
requires every control to name its side.

**What still earns its place, on the accident side.** These are gates, and they stay:

- A tool that runs with the admin credential must name its target scope on the command line.
  Invariant I6 needs a chokepoint, and a silent default sends a scope's art to the wrong bundle.
- A superuser create must name a real `users` id for `created_by`, never a `_superusers` id
  (§7.1). Assertion 18 proves it.
- Scope stays immutable for the superuser (§6.2). Assertion 19 proves it.

**The enrichment worker uses the admin credential and nothing else.** `places`, `facts`, and
`sources` are unscoped T5 collections, so no `users` identity can write them and no scope bounds
them. The client reads them only through the §7.2 route.

---

## 8. The private module

Spec §7.7. Two properties this contract must guarantee.

**Authorship.** Kelby authors the rules; Jill reads them and cannot change them. That is T3
with `owners = [Kelby]` on Scope B. The rule does no special-casing — the membership sets
already express it. No `if user == kelby` appears anywhere in the codebase.

**Containment.** Its rows live in Scope B and cannot move (§6.2). They cannot enter an
album, an export, a share link, or another person's backup, because every one of those paths
reads through the same scoped rules.

**Required test:** with Clint's session, request every collection in §5, unfiltered, and
assert that no row carrying a Scope B id is returned by any of them. Not "the private
collections" — **every** collection.

---

## 9. The isolation test suite

This is the deliverable that makes the rules trustworthy. It runs on every schema change.

**Fixture:** the reference trip. Four users, five scopes, at least two rows per collection
per scope.

| # | Assertion |
|---|---|
| 1 | For each user and each collection: an unfiltered list returns only rows in that user's scopes |
| 2 | Direct `view` by id on an out-of-scope row returns 404, for every collection |
| 3 | Create with a `scope` the user does not belong to returns 403 |
| 4 | Update that changes `scope` is rejected |
| 5 | `created_by` sent by the client is discarded and replaced |
| 6 | A T2 row cannot be updated by a non-author in the same scope |
| 7 | A T3 row cannot be written by an `editor` who is not an `owner` |
| 8 | A T4 row is invisible to every other member of its own scope |
| 9 | A file attached to a T4 row is unreachable by URL from an out-of-scope session |
| 10 | Removing a user from `members` immediately ends read access |
| 11 | Removing the last owner is rejected |
| 12 | Adding to `editors` without `members` is rejected |
| 13 | A user with no scopes sees zero rows in every collection |
| 14 | Assertion 1 repeated with an expired token, then with no token |
| 15 | Clint's session returns no Scope B row from any collection (§8) |
| 16 | No client can list `invites`. Every user session gets a 403 or 404, never a row |
| 17 | Redeeming an invite adds no scope membership. Every `scopes` membership set is byte-identical before and after the redemption |
| 18 | A superuser create of a scoped row without a real `users` id for `created_by` fails with a clear message (§7.1) |
| 19 | A superuser cannot change `scope` after create (§6.2) |
| 20 | Deleting a user who is still a scope member succeeds and clears every peer list (§7.6) |
| 21 | Deleting a user who authored a scoped row fails. The authored row survives the attempt (§7.6) |
| 22 | A user removed from a scope keeps `created_by` on their rows. The remaining members read those rows and cannot update a T2 row (§7.6) |
| 23 | A traveler outside Scope A reads no `trips` row. The same traveler reads their own scope rows (§5.2) |
| 24 | `visible_peers` is granted on scope join and revoked on scope removal (§7.1) |
| 25 | A second `POST /api/tp/register` with an already-redeemed code fails. The call creates no `devices` row (§7.5) |

**Assertion 1 must be generated, not hand-written.** It iterates the live collection list.
A collection added without a rule then fails the suite on the day it appears, which is the
only mechanism that survives contact with new features.

**The numbers in this table are requirement ids, not test names.**
`D:\projects\tripplanner\host\tests\access\isolation.test.js` numbers its own cases in the order they
were written, and the two sequences diverged when the 2026-08-15 amendment added assertions 16
and 17 for `invites`, which shipped only with migration `020`. The gate owes the contract the
assertion, never the number. Every row of this table must map to at least one live case, and the
test comment names the row it satisfies.

---

## 10. Feature intake — for new ideas

Jill's feature ideas arrive as behavior. They become schema. Each one answers five questions
before any collection is created.

1. **Which scope does a row belong to?** Personal, couple, trip, or new.
2. **Who may create one?** Any member, editors only, or the owner.
3. **Who may edit one after creation?** Author only, editors, or owner.
4. **Is any part of it default-deny?** If a human might regret one row reaching one person,
   the answer is T4 plus a promotion path.
5. **Does it reference reference data?** If yes, it reads through the §7.2 route.

The answers map to a template in §4. A feature that cannot answer question 1 is not
specified yet.

**A new feature carries no open item into this document.** Answer the five questions, name the
template, and write the rule in the section that owns the subject. A contract with a list of
items for later is a contract that nobody can trust on the day it matters.

