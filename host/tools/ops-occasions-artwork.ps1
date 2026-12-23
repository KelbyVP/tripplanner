# Copy the wired derivation hook set from this repo onto the house pb_hooks.
# ASCII only. Does not restart PocketBase; run register-and-start.ps1 -Restart
# on the house server after the copy.
#
# The filename is historical. This ships the WHOLE wired set, not one subject:
# there is one engine now (invariant I3), under pb_hooks/pipeline/, and every
# subject and asset type rides it. Half a hook set makes PocketBase refuse to
# boot, so the list is held to the tree by
# tests/tools/ops_file_list.test.js, which walks the transitive require closure
# from EVERY pb_hooks/*.pb.js found on disk - not from a hand-picked subset of
# them. A root set that omits a wired half made that walk read as covered while
# covering nothing, which is how reminders_eval.pb.js stayed unlisted.
$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "ops-common.ps1")
$topo = Get-TripPlannerTopology
$src = (Resolve-Path (Join-Path $PSScriptRoot "..\pb_hooks")).Path
$dst = Join-TripPlannerPath (Get-TripPlannerPbDir $topo) "pb_hooks"
if (-not (Test-Path $dst)) {
  Write-Host "FAIL missing $dst"
  exit 1
}
# Every file reachable by require from a wired half. Catalog AFTER_WRITE names
# must exist in after_write_lib, the dispatch module must arrive with the
# kernel that calls it, and every pipeline module must arrive, or PocketBase
# refuses to boot.
#
# denorm.pb.js and dispatch/after_write.js travel together. The kernel moved to
# model hooks (C1) and calls dispatch/after_write.js; scope_lib.js no longer
# exports runAfterWriteChecks. A destination that got the new scope_lib.js but
# kept the old denorm.pb.js would raise on the first scoped write.
$files = @(
  "catalog.js",
  "collection_rules.js",
  "shared/scope_lib.js",
  "shared/after_write_lib.js",
  "denorm.pb.js",
  "dispatch/after_write.js",
  # TDD step 2.3: denorm.pb.js is registration only now and every kernel body
  # is in dispatch/kernel.js. Ship the .pb.js without it and the first write on
  # the destination throws at require time.
  "dispatch/kernel.js",
  # Brief 14: the request-level body-guard engine and its pure lib. denorm.pb.js
  # requires dispatch/request_body.js on every create and update request, and
  # after_write_lib.js requires checkin_lib.js for assertCheckinRefs. Half of
  # this pair on the destination throws at require time on the first write.
  "dispatch/request_body.js",
  "shared/checkin_lib.js",
  # Brief 12: after_write_lib.js requires ashore_lib.js for assertDayAshore,
  # and ashore_lib.js re-exports timeline_lib.js's parser, which drags in the
  # cash planner and its two companions. Ship all five or the first days write
  # on the destination throws at require time - the seed re-run included.
  "shared/ashore_lib.js",
  # Brief 20: after_write_lib.js requires intown_lib.js for
  # rebuildInTownWindows, and intown_lib.js requires intown_pack.js.
  # Missing either, the first days write on the destination throws at
  # require time.
  "intown/intown_lib.js",
  "intown_pack.js",
  # TDD step 2.9: after_write_lib.js requires likeness_lib.js for
  # assertLikenessConsent, which artworks now registers alongside its scope
  # check. Missing here, the first artwork write on the destination throws at
  # require time.
  "assets/likeness_lib.js",
  # TDD step 2b.7: after_write_lib.js requires quota_lib.js for
  # assertQuotaTarget, and quota_lib.js reads its variable list from the
  # packing attribute pack (TDD step 2b.6, which packing_attributes.js also
  # reads). Missing either, the first quota_targets write on the destination
  # throws at require time.
  "packing_attributes_pack.js",
  "packing/quota_lib.js",
  "packing/packing_lib.js",
  "packing/packing_stages.js",
  # TDD steps 2b.1 and 2b.2: timeline_lib.js and reminders_lib.js read their
  # enumerations and their occasion templates from these two generated pack
  # twins instead of holding their own copies. Ship the libs without the
  # packs and the first days or documents write on the destination throws
  # at require time.
  "vocabulary_pack.js",
  "shared/day_kind_lib.js",
  "timeline_pack.js",
  "shared/timeline_lib.js",
  # TDD step 2b.3: cash_planner_lib.js, entry_rules_lib.js,
  # reminders_lib.js and packing_lib.js all require pack_lib.js for the pack
  # validator, the case-fold lookup, the detail truncation, cmpDate and
  # makeNotice. Ship any of them without it and the hook set fails to load.
  "shared/pack_lib.js",
  "cash/cash_planner_lib.js",
  "cash_defaults_pack.js",
  "reminders/reminders_lib.js",
  # The reminder evaluator is a wired half too, and it was named by no ops
  # script until now. The author-admission fix rewrote the evaluator to
  # decide admission BEFORE app.delete(); the new kernel beside the old
  # evaluator deletes a cutover task and then fails its re-create, logged and
  # swallowed by runEvaluation's per-notice catch. Ship the evaluator, the cron
  # and delivery halves that load it, and its five transitive libraries.
  # reminders_eval_io.js is the evaluator body: it held the .pb.js suffix
  # until the 2026-08-25 boot showed a *.pb.js cannot export (no `module` in
  # the entry-script JSVM), so it is a lib now and the old name is retired.
  "reminders.pb.js",
  "reminders_eval_io.js",
  "reminders/reminders_eval_lib.js",
  "reminders_util.js",
  "deliver_plan.js",
  "reminders_deliver.pb.js",
  # TDD step 2b.5: task_cutover_lib.js, reminders_util.js and
  # reminders_lib.js read concern-key policy from this pack instead of
  # each holding its own string literal. Ship them without it and the
  # first task write on the destination throws at require time.
  "task_policy_pack.js",
  "reminders/task_policy_lib.js",
  "reminders/task_cutover_lib.js",
  "entry/entry_rules_lib.js",
  "entry/entry_display_lib.js",
  "entry_rules_pack.js",
  "shared/prompt_bundle_lib.js",
  # The membership/visibility hook on scopes itself. Same class: a wired half
  # that loads scope_lib.js and never travelled with it.
  "scopes.pb.js",
  "derive.pb.js",
  "artwork.pb.js",
  # TDD step 2.3: the two lifecycle bodies moved out of their .pb.js files, so
  # each wired half now depends on a lib that must travel with it.
  "assets/artwork_lifecycle_lib.js",
  # The status ladder, provenance gate and post-approval freeze both asset
  # types run over their own field list. Both lifecycle libs require it.
  "assets/asset_lifecycle_lib.js",
  "assets/artwork_prompt_lib.js",
  "artwork_style_pack.js",
  "caption.pb.js",
  "assets/caption_lifecycle_lib.js",
  "assets/caption_lib.js",
  "caption_voice_pack.js",
  # Walk minutes: the third asset type. There is no walk.pb.js on purpose - a
  # walk row is written by derive.pb.js and by superuser tools, never by a
  # per-asset request-path hook. WALK_DESCRIPTOR names both files below, and
  # ops_file_list.test.js fails until both are here.
  "assets/walk_lib.js",
  "walk_method_pack.js",
  "shared/hash_lib.js",
  # The subject key, seed and attempt primitives artwork_prompt_lib.js and
  # walk_lib.js both answer from. Missing here, both raise at require time.
  "shared/ident_lib.js",
  "packing_climate_pack.js",
  # TDD Phase 1. denorm.pb.js -> dispatch/kernel.js requires delete_outcomes.js
  # at boot (assertTable) and sync_lib.js on every scoped write (applyRev), and
  # sync_lib.js reads pack_lib.js for the stored-json normaliser, and
  # synced_collections_pack.js for the collections POST /api/tp/sync/push will
  # merge into at all (D-4). Missing here, every scoped write raises at require
  # time, so the pack ships with the lib and not on its own schedule.
  "delete_outcomes.js",
  "shared/sync_lib.js",
  "synced_collections_pack.js",
  # TDD step 1.18 (gap C28): after_write_lib.js requires license_lib.js for
  # assertSourceLicense.
  "license_lib.js",
  # The four Phase 1 routes (steps 1.7, 1.8, 1.14, 1.17). routes.pb.js is a
  # wired half like scopes.pb.js: registration only, with every body in
  # routes_lib.js, which reaches invite_lib.js, invite_words.js and
  # reference_lib.js. A destination that got the .pb.js without them 500s on
  # the first request to any of the four.
  "routes.pb.js",
  "routes/routes_lib.js",
  "routes/intown_route_lib.js",
  "routes/route_common.js",
  "routes/invite_route_lib.js",
  "routes/sync_push_route_lib.js",
  "routes/sync_pull_route_lib.js",
  "routes/reference_route_lib.js",
  "routes/invite_lib.js",
  "invite_words.js",
  "routes/reference_lib.js",
  "routes/ask_lib.js",
  "routes/ask_route_lib.js",
  "port_climate_pack.js",
  "port_phrases_pack.js",
  "pipeline/coalesce.js",
  "pipeline/context.js",
  "pipeline/contract.js",
  "pipeline/descriptors.js",
  "pipeline/enqueue.js",
  "pipeline/load.js",
  "pipeline/resolve.js",
  "shared/ids_lib.js",
  "shared/date_lib.js",
  "shared/subject_facts_lib.js",
  "shared/lifecycle_lib.js",
  "shared/record_lib.js",
  "shared/pack_load_lib.js",
  "shared/text_lib.js",
  "shared/notice_lib.js"
)
# The seven per-subject hooks the engine replaced. Left in place on the
# destination they would be a SECOND wired half, and every subject would
# enqueue twice, so the deploy deletes them rather than merely stopping.
$retired = @(
  # Renamed to reminders_eval_io.js (a lib): as a .pb.js its module.exports
  # line raised ReferenceError at boot on 2026-08-25. Left in place it would
  # print that error on every start.
  "reminders_eval.pb.js",
  "days_artwork.pb.js",
  "days_artwork_lib.js",
  "days_caption.pb.js",
  "days_caption_lib.js",
  "occasions_artwork.pb.js",
  "occasions_artwork_lib.js",
  "occasions_caption.pb.js"
)
foreach ($sub in @("pipeline", "dispatch", "shared", "routes", "packing", "reminders", "assets", "entry", "cash", "intown")) {
  $subDst = Join-Path $dst $sub
  if (-not (Test-Path $subDst)) {
    New-Item -ItemType Directory -Path $subDst | Out-Null
    Write-Host ("created " + $sub + " directory")
  }
}
foreach ($n in $files) {
  $from = Join-Path $src $n
  $to = Join-Path $dst $n
  if (-not (Test-Path $from)) { throw "missing $from" }
  Copy-Item -Path $from -Destination $to -Force
  Write-Host ("copied " + $n)
}
foreach ($n in $retired) {
  $gone = Join-Path $dst $n
  if (Test-Path $gone) {
    Remove-Item -Path $gone -Force
    Write-Host ("removed retired " + $n)
  }
}
Write-Host "OK hooks copied. Restart PocketBase on $($topo.host_name)."
