# Locked Decisions — TripPlanner

Every ruling in this file is a hard stop-line under `D:\Projects\docs\shared-notes.md` §8. No coding agent, auditor, remediation pass, or subagent may weaken, remove, bypass, or work around any lock below. If you believe a ruling is wrong or that another approach better serves Kelby's goal, **STOP before editing any enforcing code, prompt, linter, or test**, explain in chat (1) what Kelby ruled and why, and (2) why you propose a change, and wait for Kelby's direct yes/no approval.

---

## Lock: gemini_subscription_quota_only_zero_overage

**What Kelby ruled:** Kelby approved using his Gemini API for the text fallback (`POST /api/tp/ask`, `POST /api/tp/journal/draft`, and `host/tools/text-fallback.mjs`) **only within the monthly API credit and quota limits included with his subscription, with zero pay-per-token overage beyond that**. Prompts may carry only plain text and public place or itinerary context (`place_name`, `country`, `date`, `kind`, `ashore_minutes`, `weather_summary`, `question`, `occasions` labels and times, `photo_count`, `voice_count`, `spend_summary`) and must never carry personal photos, audio, video, base64 blobs, wardrobe photos, `med_plans`, private couple-module data, or raw tokens. Code must hard-lock `allowPaidOverage` to `false` and fall back immediately to cached local facts when the API key is unset, the monthly included budget cap is reached, or HTTP `429` occurs (with zero retry spam on `429`).

**Why:** Protects traveler privacy by keeping personal media, medical records, and private couple data off external APIs, and prevents unapproved on-demand cloud billing (`D:\Projects\docs\shared-notes.md` §3).

**Enforced by:** `host/pb_hooks/routes/ask_lib.js` (`findForbiddenFields`, `sanitizePublicContext`, `evaluateGeminiBudget`, `answerPortQuestionOffline`, `draftJournalOffline`), `host/pb_hooks/routes/ask_route_lib.js`, `host/tools/text-fallback.mjs`, and `host/tests/locked_decisions.test.js`.

---

## Lock: offline_first_network_in_host_only

**What Kelby ruled:** TripPlanner is offline-first. Only `host/` may link `Qt6::Network` or perform network I/O; `kit/`, `client/`, `features/`, and `app/` must remain completely off the network.

**Why:** Guarantees that core itinerary planning, leave-by countdowns, on-device CLIP/face screening, and memory capture work reliably with zero shipboard or port connectivity.

**Enforced by:** `tp_forbid_network` in `CMakeLists.txt`, `tools/gates/ui-static.ps1` (`no-network` gate), `tools/keel-check.ps1`, and `host/tests/locked_decisions.test.js`.

---

## Lock: default_deny_personal_media_sharing

**What Kelby ruled:** Captured personal media in `memories` stays author-only (`T4`). Sharing a photo, video, or voice note into a trip or couple scope requires explicit traveler approval (`share_proposals`, `T4`) that copies the approved item into `published_media` (`T1`).

**Why:** Prevents accidental exposure of private photographs or recordings to other travelers before on-device screening and explicit consent (`docs/product-spec.md` §10.7, `docs/access-control-contract.md` §7.4).

**Enforced by:** `host/pb_hooks/collection_rules.js` (`TEMPLATE_OF.memories = "T4"`, `TEMPLATE_OF.share_proposals = "T4"`, `TEMPLATE_OF.published_media = "T1"`), `host/tests/access/isolation.test.js`, and `host/tests/locked_decisions.test.js`.

---

## Lock: no_silent_last_write_wins_conflicts

**What Kelby ruled:** Concurrent conflicting offline edits must never be silently overwritten by last-write-wins. Contested field writes create a `conflicts` record under template `T6` with `createRule: null` and `deleteRule: null`, preserving every version until all participants agree or a scope owner resolves the conflict.

**Why:** Preserves traveler trust and prevents silent data loss when offline devices sync after a port day (`docs/product-spec.md` §13.2, `docs/access-control-contract.md` §4 `T6`).

**Enforced by:** `host/pb_hooks/collection_rules.js` (`TEMPLATE_OF.conflicts = "T6"`, `RULES.T6.createRule = null`, `RULES.T6.deleteRule = null`), `host/pb_hooks/shared/sync_lib.js`, `host/pb_hooks/routes/sync_push_route_lib.js`, and `host/tests/locked_decisions.test.js`.

---

## Lock: never_touch_health_tracker_port_8090

**What Kelby ruled:** Port `8090` on `SERVER-2019` belongs to Health Tracker. TripPlanner runs exclusively on port `8091` and must never stop, bind, write to, or target port `8090` as a TripPlanner server or restore-rehearsal instance.

**Why:** Protects a separate live family service sharing `SERVER-2019` from accidental downtime or data corruption (`CLAUDE.md` §3).

**Enforced by:** `isHealthTrackerUrl` in `host/tools/lib/pb-connect.mjs`, `refuseHealthTracker` in `host/tools/content-manifest-lib.mjs`, `probeEnv` in `host/tools/verify-prod.mjs`, `host/tools/topology.json`, and `host/tests/locked_decisions.test.js`.

---

## Lock: no_time_cutoffs_on_long_jobs

**What Kelby ruled:** Background workers, asset watchers, and long-running transfers or renders must not enforce hard wall-clock execution time cutoffs that kill progressing work (`ExecutionTimeLimit = "PT0S"` and event-driven watching without polling timers).

**Why:** Killing an active image render, model pass, or sync transfer wastes compute and leaves partial state (`D:\Projects\docs\shared-notes.md` §7).

**Enforced by:** `host/tools/register-asset-worker.ps1` (`ExecutionTimeLimit = "PT0S"`), `host/tools/asset-watch-lib.mjs`, `host/tests/tools/worker_secret.test.js`, `host/tests/tools/asset_watch.test.js`, and `host/tests/locked_decisions.test.js`.
