/**
 * Synced-collection pack twin (which collections a device may push).
 * Keep in sync with kit/data/sync_collections/packs/2026.09.1.json via host/tools/sync-synced-collections.mjs
 */
module.exports = {
  "pack_version": "2026.09.1",
  "rule": "A collection syncs only where the SERVER already asserts what makes two rows the same row. Everything else is listed under not_yet with the reason, and a collection in neither list fails the gate.",
  "syncs": [
    {
      "name": "packing_plans",
      "natural_key": [
        "trip",
        "traveler"
      ],
      "tombstones": false,
      "policy": "preserve-every-version",
      "basis": "host/tools/escape-packing.mjs refuses two plans for one traveler on one trip as a PACKING_PLAN_DUP grain collision, so the server already treats trip+traveler as the identity of a plan. Brief 17 is the client's write consumer (item_states)."
    },
    {
      "name": "push_tokens",
      "natural_key": [
        "token"
      ],
      "tombstones": true,
      "policy": "preserve-every-version",
      "basis": "idx_push_tokens_token is a full unique index on token. Tombstones because a revoked token that arrives as an absence is indistinguishable from a token this device never saw, and delivery would keep going to a handset that was handed on."
    },
    {
      "name": "backup_targets",
      "natural_key": [
        "scope"
      ],
      "tombstones": true,
      "policy": "preserve-every-version",
      "basis": "idx_backup_targets_scope is a full unique index on scope: one row per scope by construction (TDD 6.8.7, C27/D26). Tombstones because a backup target that was deleted must stop being used, and an absence would read as never configured."
    },
    {
      "name": "intown_windows",
      "natural_key": [
        "scope",
        "place_name",
        "country",
        "first_date",
        "last_date"
      ],
      "tombstones": false,
      "policy": "preserve-every-version",
      "basis": "idx_intown_windows_natural is a full unique index on (scope, place_name, country, first_date, last_date), so the server asserts a window's identity (Brief 20 K23). No op deletes a window - rebuildInTownWindows (host/pb_hooks/intown_lib.js) upserts only - so an absence reads as never seen, and no tombstone is needed."
    },
    {
      "name": "intown_votes",
      "natural_key": [
        "window",
        "created_by"
      ],
      "tombstones": false,
      "policy": "preserve-every-version",
      "basis": "idx_intown_votes_author is a full unique index on (window, created_by): one ballot per traveler per window (Brief 20 K22). No op deletes a ballot - the vote ops are GET by window+author, POST-if-missing and PATCH marks - so an absence reads as never cast, and no tombstone is needed."
    }
  ],
  "not_yet": [
    {
      "name": "devices",
      "reason": "T7 and route-owned: POST /api/tp/register is the only writer (TDD 6.4.14), so a device row is minted by the server, not merged from one."
    },
    {
      "name": "trips",
      "reason": "Seeded server-side. No client writes one, and no unique index names what would make two trips the same trip."
    },
    {
      "name": "segments",
      "reason": "Seeded server-side beside its trip; Phase G still moves its columns (G.3-G.5), so a key declared now would name columns that are being renamed."
    },
    {
      "name": "days",
      "reason": "Seeded server-side. trip+date is the obvious grain, but no index or tool asserts it, so declaring it here would make this pack the author of a rule the server does not hold."
    },
    {
      "name": "occasions",
      "reason": "The subject key ARTWORK_OF.occasions uses (date, start, label) for artwork, and TDD step 2.7 records that two rows identical in those three share one plate. That is a plate key, not a row identity, and the difference is exactly what a merge would get wrong."
    },
    {
      "name": "activities",
      "reason": "Seeded server-side under its occasion. No client write and no asserted grain."
    },
    {
      "name": "travelers",
      "reason": "Seeded server-side. Identity is the row id everywhere the tree uses it."
    },
    {
      "name": "documents",
      "reason": "Brief 03 reads them; nothing on the client writes one, and a document's identity is its file, which the media plane owns (TDD 6.8)."
    },
    {
      "name": "med_plans",
      "reason": "No client screen writes one."
    },
    {
      "name": "tasks",
      "reason": "idx_tasks_concern is a PARTIAL unique index (WHERE concern_key != ''), so it identifies only the rows that carry a concern key. A registry has no per-row predicate, and a key that holds for some rows silently merges the rest."
    },
    {
      "name": "expenses",
      "reason": "Money has no screen (TDD step 3.8: nav.money is listed and disabled), so nothing writes one yet."
    },
    {
      "name": "cash_plans",
      "reason": "Same as expenses: no screen, no writer."
    },
    {
      "name": "items",
      "reason": "Migration 020 step 1.20 removes items.state and moves per-trip state to packing_plans.item_states, so the field a client would push is being taken off this collection."
    },
    {
      "name": "outfits",
      "reason": "No client screen writes one."
    },
    {
      "name": "attribute_packs",
      "reason": "Curated pack data, twinned and gated (2b.6). A device must not push over it."
    },
    {
      "name": "quota_targets",
      "reason": "Curated beside the attribute pack; target_expr is authored by quota_lib, not by a device (2b.7)."
    },
    {
      "name": "memories",
      "reason": "T4 and default-deny. The media plane's own steps (TDD 6.8.1-6.8.5) own promotion and sharing, and Brief 19 PR 6 still gates share on a screening model."
    },
    {
      "name": "albums",
      "reason": "Media plane, step 6.8.4. No client writer today."
    },
    {
      "name": "album_media",
      "reason": "Media plane join rows, written where an album is (6.8.4)."
    },
    {
      "name": "share_proposals",
      "reason": "Media plane, and share stays disabled until Brief 19 PR 6 flips the gate."
    },
    {
      "name": "conflicts",
      "reason": "The conflict record itself. It is written by the push route (routes_lib.writeConflicts) as the OUTCOME of a merge; a device that pushed one would be arguing its own case."
    },
    {
      "name": "device_clocks",
      "reason": "Brief 15 K39 clock anchors are device-local by design: this device's own boot ids and monotonic readings mean nothing on another handset."
    },
    {
      "name": "sync_log",
      "reason": "Server-side bookkeeping about sync. Pushing it through sync is circular."
    },
    {
      "name": "notice_log",
      "reason": "Append-only delivery evidence (host/tools/lib/append-only.mjs). Rows are events, not a row two devices can both edit."
    },
    {
      "name": "artworks",
      "reason": "idx_artworks_live is PARTIAL (live rows only) and the rows are pipeline output: the worker leases and renders, the client reads a bundle (Brief 08)."
    },
    {
      "name": "captions",
      "reason": "idx_captions_pending is PARTIAL and, like artworks, these are pipeline output the client only reads (Brief 09)."
    },
    {
      "name": "walks",
      "reason": "idx_walks_pending is PARTIAL; walk minutes are pipeline output exported as a bundle (Brief 13)."
    },
    {
      "name": "checkins",
      "reason": "An event stream, not editable rows: idx_checkins_trip_created and idx_checkins_author_created are both non-unique, and Brief 14 K11 has a traveler share repeatedly through a day. Two check-ins are two facts, never one row to merge."
    },
    {
      "name": "published_media",
      "reason": "The published surface of the media plane (step 1.6, S15). Publication happens through the share flow, which is not built."
    },
    {
      "name": "album_exclusions",
      "reason": "Media plane, step 1.12 / 6.8.4. No client writer today."
    },
    {
      "name": "taste_profiles",
      "reason": "Brief 20 K4/K5: T4 personal interview answers, author-only by template. No index names what would make two profiles the same row, and no cross-device consumer of the raw profile exists in the tree; the trip-visible projection is intown_interests."
    },
    {
      "name": "intown_interests",
      "reason": "Brief 20 K5: a tags-only projection the device derives from its own T4 profile. No server tool or index asserts a row's identity."
    },
    {
      "name": "intown_options",
      "reason": "Brief 20: options come from the shipped option pack (host/pb_hooks/intown_pack.js), the same shape as the curated packs a device must not push over. No index asserts an option's identity."
    },
    {
      "name": "intown_itineraries",
      "reason": "Brief 20 K33: the receipt is minted by POST /api/tp/intown/commit with server privilege, the way POST /api/tp/register mints a device. A commit receipt is not merged from a device."
    }
  ]
}
