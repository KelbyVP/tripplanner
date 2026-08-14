# TripPlanner — Access Control Contract

**Status:** Draft 1, 2026-08-11
**Governs:** the PocketBase schema and every collection API rule
**Depends on:** `product-spec.md` §2 (scopes), §3 (data model), §14.7 (PocketBase risk)

This document is the authority on who can read and write each row. The schema serves this
document, not the reverse. A collection that this document does not cover must not ship.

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

Five shapes cover every collection. Each collection in §5 names one.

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

---

## 5. Collection inventory

Every collection in spec §3, plus the ones the rules themselves need. **Any collection
absent from this table must not ship.**

### Access spine

| Collection | Template | Notes |
|---|---|---|
| `users` | auth | PocketBase auth collection. `viewRule` limited to co-members; see §7.1 |
| `scopes` | special | See §5.1 |
| `devices` | T4 | Owner sees own devices only |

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
| `trips` | T1 | See §5.2 — a trip is multi-scope |
| `segments` | T1 | |
| `days` | T1 | |
| `places` | T5 | Server-only API rules null today; not client-synced offline (Brief 05). Labels on device use activity/occasion text until §7.2 |
| `occasions` | T1 | Brief 05: optional `label`. AFTER_WRITE: day exists; scope matches day |
| `activities` | T1 | Brief 05: optional `name`. AFTER_WRITE: occasion exists; scope matches occasion |

#### 5.2 Trips are the one shared object

Four travelers sail one ship. The itinerary is not private, but `trips` still carries a
single `scope` field, and that scope is the trip-wide one (Scope A). Personal rows point at
personal scopes and reference the trip by id.

**Consequence:** a member of Scope B who is not in Scope A cannot read the trip row. That is
correct and it must be handled in the UI, not by loosening the rule. Scope A membership is
what makes a trip visible.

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
| `memories` | T4 | Author-only. Live rules stay T4. Promotion as specified in §7.4 cannot work on a single T4 collection: a copy in a shared scope is still author-only. Album rows are T1, so a member can list `album_media` and then fail to read the memory file. |
| `albums` | T1 | |
| `album_media` | T1 | Join. Carries its own `scope`, matching the album |
| `share_proposals` | T4 | Author-only until approved |

### Machinery

| Collection | Template | Notes |
|---|---|---|
| `conflicts` | T1 | Visible to the scope whose row is contested |
| `artworks` | T1 | Brief 08: polymorphic subject (`subject_collection` + `subject_id`). Not in PARENT_OF. Client supplies `scope`. AFTER_WRITE `assertArtworkSubjectScope`: `subject_collection` must be an `ARTWORK_OF` key, `role` must be in that entry's `roles`, the subject row must exist, and scopes must be equal |
| `captions` | T1 | Brief 09. Polymorphic subject (`subject_collection` + `subject_id`). Not in `PARENT_OF`. Client / tool supplies `scope`. `AFTER_WRITE` `assertCaptionSubjectScope`. Members read the sentence. Editors write. |
| `device_clocks` | T4 | A device's offset is the owner's business |
| `facts` | T5 | Enrichment output. See §7.2 |
| `sources` | T5 | |
| `sync_log` | T4 | |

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

```
viewRule = @request.auth.id != "" && (id = @request.auth.id ||
           @collection.scopes.members ?= @request.auth.id && @collection.scopes.members ?= id)
```

**This expression is suspect** — it is exactly the two-row pattern §3 warns about, and here
the two `?=` may legitimately match different scope records. Two candidate fixes:

- Expose names through a server route instead of a collection rule.
- Maintain a `visible_peers` relation on each user, updated by the membership hook.

**Decide before writing the schema.** The second is more code and more obviously correct.

**Implemented:** `visible_peers` on `users`, maintained by the scopes hooks after
membership create/update/delete. Peer recompute runs in after-success hooks (not in the
request path after `e.next()`). Measured on PocketBase 0.39.5: a throw after `e.next()` in
a request hook is swallowed and the client still sees success; a throw in an after-success
hook returns 400. Membership is therefore committed first; `visible_peers` is derived and
must fail loudly if prior members cannot be read. Do not treat a lagging peer list as
acceptable silent success.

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
cannot work until a later brief splits unpromoted vs published collections, or
uses personal scopes for default-deny and T1 for the shared copy.

**Trap:** file attachments. PocketBase file URLs carry an access token but the filename is
guessable in some configurations. Verify that a file on a T4 record is unreachable by a user
outside the scope, by URL, with a valid session. That is a required test, not an assumption.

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

**Assertion 1 must be generated, not hand-written.** It iterates the live collection list.
A collection added without a rule then fails the suite on the day it appears, which is the
only mechanism that survives contact with new features.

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

---

## 11. Decisions

### Decided

1. **`users` visibility** (§7.1) — `visible_peers` on `users`, maintained by the scopes
   hooks. This does not block the schema.

### Still open

2. **File token behavior** (§7.4) — verify against PocketBase v0.39.5 before relying on it.
3. **Scope A membership as the trip gate** (§5.2) — confirm no traveler is meant to see the
   itinerary without joining the trip scope.
4. **Deleted-member data.** When a user leaves a scope, their rows stay. Confirm that is
   intended, and decide whether authorship survives account deletion.
5. **Admin token custody.** T5 collections are written by the enrichment worker. Decide
   where that token lives and how it rotates.
