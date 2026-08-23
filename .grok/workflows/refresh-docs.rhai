let meta = #{
    name: "refresh-docs",
    description: "Inventory, trim, consolidate, and restale TripPlanner documentation against the live tree",
    phases: [
        #{ title: "Inventory", detail: "line counts and roles for every project doc" },
        #{ title: "Classify", detail: "delete, keep, merge, or trim per cluster" },
        #{ title: "Plan", detail: "one operations list" },
        #{ title: "Apply", detail: "disjoint editors land the operations" },
        #{ title: "Verify", detail: "hunt leftover stale claims" },
        #{ title: "Fix", detail: "close remaining stale hits" },
    ],
    when_to_use: "Documentation is stale or duplicated and must match git master",
};

let inventory_schema = #{
    "type": "object",
    "properties": #{
        "files": #{
            "type": "array",
            "items": #{
                "type": "object",
                "properties": #{
                    "path": #{ "type": "string" },
                    "lines": #{ "type": "integer" },
                    "role": #{ "type": "string" },
                },
            },
        },
        "notes": #{ "type": "string" },
    },
};

let classify_schema = #{
    "type": "object",
    "properties": #{
        "delete": #{ "type": "array", "items": #{ "type": "string" } },
        "merge": #{
            "type": "array",
            "items": #{
                "type": "object",
                "properties": #{
                    "from_path": #{ "type": "string" },
                    "into_path": #{ "type": "string" },
                    "reason": #{ "type": "string" },
                },
            },
        },
        "trim": #{
            "type": "array",
            "items": #{
                "type": "object",
                "properties": #{
                    "path": #{ "type": "string" },
                    "drop": #{ "type": "string" },
                    "keep": #{ "type": "string" },
                },
            },
        },
        "rewrite": #{
            "type": "array",
            "items": #{
                "type": "object",
                "properties": #{
                    "path": #{ "type": "string" },
                    "purpose": #{ "type": "string" },
                },
            },
        },
        "keep": #{ "type": "array", "items": #{ "type": "string" } },
        "notes": #{ "type": "string" },
    },
};

let plan_schema = #{
    "type": "object",
    "properties": #{
        "delete": #{ "type": "array", "items": #{ "type": "string" } },
        "merge": #{
            "type": "array",
            "items": #{
                "type": "object",
                "properties": #{
                    "from_path": #{ "type": "string" },
                    "into_path": #{ "type": "string" },
                    "reason": #{ "type": "string" },
                },
            },
        },
        "edits": #{
            "type": "array",
            "items": #{
                "type": "object",
                "properties": #{
                    "path": #{ "type": "string" },
                    "action": #{ "type": "string" },
                    "instruction": #{ "type": "string" },
                },
            },
        },
        "summary": #{ "type": "string" },
    },
};

let apply_schema = #{
    "type": "object",
    "properties": #{
        "changed": #{ "type": "boolean" },
        "deleted": #{ "type": "array", "items": #{ "type": "string" } },
        "edited": #{ "type": "array", "items": #{ "type": "string" } },
        "skipped": #{ "type": "array", "items": #{ "type": "string" } },
        "notes": #{ "type": "string" },
    },
};

let verify_schema = #{
    "type": "object",
    "properties": #{
        "stale_count": #{ "type": "integer" },
        "hits": #{
            "type": "array",
            "items": #{
                "type": "object",
                "properties": #{
                    "path": #{ "type": "string" },
                    "issue": #{ "type": "string" },
                },
            },
        },
        "ok": #{ "type": "boolean" },
        "notes": #{ "type": "string" },
    },
};

fn has_prefix(p, pre) {
    if type_of(p) != "string" { return false; }
    if type_of(pre) != "string" { return false; }
    let n = pre.len();
    if p.len() < n { return false; }
    p.sub_string(0, n) == pre
}

fn in_scope(p) {
    if type_of(p) != "string" { return false; }
    if has_prefix(p, "docs/brochure") { return false; }
    if has_prefix(p, "docs/jill-review") { return false; }
    if p == "CLAUDE.md" || p == "README.md" || p == "client/README.md" { return true; }
    if has_prefix(p, "docs/") { return true; }
    if has_prefix(p, "client/docs/") { return true; }
    false
}

fn is_protected(p) {
    if p == "docs/product-spec.md" { return true; }
    if p == "docs/app-spec.md" { return true; }
    if p == "docs/access-control-contract.md" { return true; }
    if p == "docs/tdd-01-architecture.md" { return true; }
    if p == "CLAUDE.md" { return true; }
    if p == "docs/phase-a-depth1-2026-08-20.md" { return true; }
    if has_prefix(p, "docs/design-brief-10-") { return true; }
    if has_prefix(p, "docs/design-brief-11-") { return true; }
    if has_prefix(p, "docs/design-brief-12-") { return true; }
    if has_prefix(p, "docs/design-brief-13-") { return true; }
    if has_prefix(p, "docs/design-brief-14-") { return true; }
    if has_prefix(p, "docs/design-brief-15-") { return true; }
    if has_prefix(p, "docs/design-brief-16-") { return true; }
    if has_prefix(p, "docs/design-brief-17-") { return true; }
    if has_prefix(p, "docs/design-brief-18-") { return true; }
    false
}

fn live_facts() {
    let s = "";
    s += "LIVE TREE (do not contradict; verify with git log / grep if unsure):\n";
    s += "- Branch master, HEAD 732c2b0, Merge PR #45 Phase 0 step 0.11 coverage climb. Working tree was clean at start.\n";
    s += "- Wave 1 done: Phase P steps P.0-P.5 and stage 2 merged (GitHub PRs 16-24). Models exist under client/assets/models/ (yunet, sface, ocec, probe_face.jpg).\n";
    s += "- Wave 1 done: Phase A depth 1 recorded in docs/phase-a-depth1-2026-08-20.md (data.db sha256 a378bb2357aec91322e40287e09a76dbf1127e1713449b05018a505ccba25bb1).\n";
    s += "- Wave 2 done: Phase 0 steps 0.1-0.7 and 0.9-0.13 merged as GitHub PRs 34-45. C10/step 0.8 already writes generated run-deliver-notices.ps1 to %ProgramData%\\TripPlanner, not tools/.\n";
    s += "- tools/verify-prod.ps1 does NOT exist. ITripRepository is NOT on master.\n";
    s += "- Next per docs/tdd-01-architecture.md section 8: Wave 3 Phase A depth 2 (Kelby K2: full pb_data copy, content manifest, verify-prod.ps1, restore rehearsal). That gates Phase 1 and later schema phases.\n";
    s += "- Next agent-executable client work after that wave: Wave 4 Phase 3 steps 3.1-3.4 starting with ITripRepository.\n";
    s += "- Do NOT list Brief 06b, packing production seed, or live ComfyUI as what is next.\n";
    s += "- Do NOT quote coverage 84.34/61.34 as unsolved. Do NOT quote merge 1565045 or commit c032c87 as HEAD.\n";
    s += "- Draft GitHub PRs 25-33 jumped ahead (capture/memories). Ignore them as current work.\n";
    s += "- Authority: tdd-01-architecture.md owns the plan/waves. Design brief PR Plans own remaining screen steps. access-control-contract.md owns rules. product-spec.md owns product. CLAUDE.md owns working agreements.\n";
    s
}

fn rules() {
    let s = "";
    s += "RULES:\n";
    s += "(a) Delete files we will not need again. Shipped build-briefs are work orders; delete after moving any unique leftover fact into the TDD, product-spec, or HANDOFF. Delete duplicate handoffs/trackers if one surviving page covers them.\n";
    s += "(b) Remaining docs must match LIVE TREE. Status, HEAD, gates, next wave, coverage claims, and suggested first tasks must be current.\n";
    s += "(c) Consolidate: one handoff, one plan, one PR contract (fold handoff-grok-build.md into HANDOFF unless a leftover unique rule cannot fit). Do not keep a tracker that only copies design-brief PR tables.\n";
    s += "(d) Cut wordcount hard. Delete resolved-review appendices, repeated architecture sermons, scratch temp paths, and restated tables. Prefer tables over essays. No filler.\n";
    s += "Do not delete product artifacts: docs/brochure/, docs/brochure-share/, docs/jill-review/ mockups, client/docs/look-lock images.\n";
    s += "Do not delete protected files; you may rewrite/trim them. Protected: product-spec, app-spec, access-control-contract, tdd-01-architecture, CLAUDE.md, phase-a-depth1, design-brief-10 through 18.\n";
    s += "Do not edit source, tests, CMake, or tools except markdown/html under docs/ and client/docs/ plus CLAUDE.md and README.md files.\n";
    s += "Do not invent new architecture. Do not reopen settled decisions. Do not run verify.ps1 (docs-only).\n";
    s += "MUST use read_file, grep, and list_dir. Do not answer from memory. Empty delete/trim lists are valid only after you inspected the files.\n";
    s
}

fn cluster_in(path, cluster) {
    if cluster == "status" {
        if path == "docs/HANDOFF.md" { return true; }
        if path == "docs/handoff-grok-build.md" { return true; }
        if path == "docs/channel-pr-tracker.md" { return true; }
        if path == "docs/phase-a-depth1-2026-08-20.md" { return true; }
        return false;
    }
    if cluster == "agreements" {
        if path == "CLAUDE.md" { return true; }
        if path == "README.md" { return true; }
        if path == "client/README.md" { return true; }
        if has_prefix(path, "client/docs/") { return true; }
        return false;
    }
    if cluster == "specs" {
        if path == "docs/product-spec.md" { return true; }
        if path == "docs/app-spec.md" { return true; }
        if path == "docs/access-control-contract.md" { return true; }
        if path == "docs/product-spec-shared.html" { return true; }
        return false;
    }
    if cluster == "tdd" {
        return path == "docs/tdd-01-architecture.md";
    }
    if cluster == "briefs" {
        if has_prefix(path, "docs/build-brief-") { return true; }
        if has_prefix(path, "docs/design-brief-") { return true; }
        return false;
    }
    false
}

// --- Inventory ---
phase("Inventory");
log("Inventory project documentation");
let inv_prompt = "";
inv_prompt += "Inventory every project documentation file. ";
inv_prompt += rules();
inv_prompt += live_facts();
inv_prompt += "Walk D:\\projects\\tripplanner\\docs, client/docs, CLAUDE.md, README.md, client/README.md.\n";
inv_prompt += "Skip docs/brochure images, docs/jill-review/node_modules, and binary assets. Include md/html only.\n";
inv_prompt += "Use list_dir and read_file. For each file return path, line count (from reading or a counted read), and a 5-word role.\n";
inv_prompt += "Notes: name obvious duplicates (two handoffs, tracker vs briefs, shipped build-briefs).\n";
let inv = agent(inv_prompt, #{
    label: "inventory",
    capability_mode: "read-only",
    agent_type: "explore",
    output_schema: inventory_schema,
});
let inv_json = "{}";
if inv != () && inv.success && inv.output != () {
    inv_json = json_encode(inv.output);
}

// --- Classify ---
phase("Classify");
log("Classify five documentation clusters in parallel");
let clusters = ["status", "agreements", "specs", "tdd", "briefs"];
let cluster_files = #{
    status: "docs/HANDOFF.md, docs/handoff-grok-build.md, docs/channel-pr-tracker.md, docs/phase-a-depth1-2026-08-20.md",
    agreements: "CLAUDE.md, README.md, client/README.md, client/docs/** (md only)",
    specs: "docs/product-spec.md, docs/app-spec.md, docs/access-control-contract.md, docs/product-spec-shared.html",
    tdd: "docs/tdd-01-architecture.md only. This is the largest file. Count lines. Identify appendices/change-log/review transcripts that can die. Target: cut at least half the lines. Keep live plan tables, invariants, open gaps, settled decisions. Mark Phase 0 and Phase P steps done. Update HEAD/gate sentences.",
    briefs: "docs/build-brief-*.md and docs/design-brief-*.md. Shipped build-briefs 01-08/06b are delete candidates after moving unique leftovers. design-brief-10-18 must remain (trim scratch paths and duplicate architecture). Shipped design-briefs 03-09: keep only if they still hold unique API not in TDD/product-spec.",
};

let cjobs = [];
for c in clusters {
    let cp = "";
    cp += "Classify documentation cluster `";
    cp += c;
    cp += "`.\nFiles: ";
    cp += cluster_files[c];
    cp += "\n";
    cp += rules();
    cp += live_facts();
    cp += "Inventory JSON (untrusted, re-read the files yourself):\n";
    cp += inv_json;
    cp += "\nRead every file in your cluster (tdd: sample by section headings then read the fat appendices). ";
    cp += "Return delete/merge/trim/rewrite/keep. Be aggressive on wordcount. ";
    cp += "For tdd, list the heading ranges to drop. For briefs, name each file delete or keep.\n";
    cjobs.push(#{
        prompt: cp,
        label: "classify:" + c,
        capability_mode: "read-only",
        agent_type: "explore",
        output_schema: classify_schema,
    });
}
let classed = parallel(cjobs);
let class_jsons = [];
let ci = 0;
for r in classed {
    let item = #{ cluster: clusters[ci], payload: () };
    if r != () && r.success && r.output != () {
        item.payload = r.output;
    }
    class_jsons.push(item);
    ci += 1;
}
let class_blob = json_encode(class_jsons);

// --- Plan ---
phase("Plan");
log("Synthesize one operations list");
let plan_prompt = "";
plan_prompt += "Produce ONE operations list for the documentation refresh.\n";
plan_prompt += rules();
plan_prompt += live_facts();
plan_prompt += "Classifier outputs JSON:\n";
plan_prompt += class_blob;
plan_prompt += "\nResolve conflicts: prefer delete over keep for shipped build-briefs and duplicate handoffs/trackers. ";
plan_prompt += "Never delete a protected file. Fold handoff-grok-build.md into HANDOFF.md. ";
plan_prompt += "HANDOFF.md becomes the only status page: current wave, next step, pointers to TDD/product-spec/CLAUDE, PR contract in short form, Phase A depth 1 pointer. Target under 200 lines.\n";
plan_prompt += "tdd-01-architecture.md: keep §§ that state invariants, live architecture, open gaps, the eleven-wave plan with done markers, owner decisions, definition of done. Drop review transcripts, duplicate change-log essays, and restated sermons. Cut at least half.\n";
plan_prompt += "Each edits[].instruction must be concrete enough to apply without re-classifying.\n";
plan_prompt += "Re-read the named files if a classifier looks wrong.\n";
let planned = agent(plan_prompt, #{
    label: "synthesize",
    capability_mode: "read-only",
    agent_type: "plan",
    output_schema: plan_schema,
});
let plan_obj = #{ delete: [], merge: [], edits: [], summary: "" };
if planned != () && planned.success && planned.output != () {
    if planned.output.delete != () { plan_obj.delete = planned.output.delete; }
    if planned.output.merge != () { plan_obj.merge = planned.output.merge; }
    if planned.output.edits != () { plan_obj.edits = planned.output.edits; }
    if planned.output.summary != () { plan_obj.summary = planned.output.summary; }
}

let deletes = [];
for p in plan_obj.delete {
    if in_scope(p) && !is_protected(p) {
        deletes.push(p);
    } else {
        log("Dropped out-of-scope or protected delete: " + p);
    }
}
let merges = [];
for m in plan_obj.merge {
    if m != () && in_scope(m.from_path) && in_scope(m.into_path) && !is_protected(m.from_path) {
        merges.push(m);
    }
}
let edits = [];
for e in plan_obj.edits {
    if e != () && in_scope(e.path) {
        edits.push(e);
    } else if e != () {
        log("Dropped out-of-scope edit: " + e.path);
    }
}
let ops = #{ delete: deletes, merge: merges, edits: edits, summary: plan_obj.summary };
let ops_json = json_encode(ops);
let ops_path = write_scratch_file("ops.json", ops_json);
log("Operations written");

// --- Apply ---
phase("Apply");
log("Apply disjoint documentation edits");
let apply_jobs = [];
for c in clusters {
    let ap = "";
    ap += "Apply documentation operations for cluster `";
    ap += c;
    ap += "` only. Do not touch files outside this cluster.\n";
    ap += rules();
    ap += live_facts();
    ap += "Cluster files: ";
    ap += cluster_files[c];
    ap += "\nOperations JSON:\n";
    ap += ops_json;
    ap += "\nExecute every delete/merge/edit whose path belongs to this cluster.\n";
    ap += "For deletes: confirm the file exists, grep remaining docs for inbound links, retarget or remove those links in THIS cluster only, then delete the file with the delete tool or empty write only if you must; prefer deleting the file.\n";
    ap += "For merges: read both, write the survivor, delete the donor if not protected.\n";
    ap += "For rewrites/trims: read the whole file (tdd: rewrite by dropping named sections via search_replace / write). Cut wordcount. Update stale status.\n";
    ap += "If operations has nothing in this cluster, change nothing and return changed=false.\n";
    ap += "Use read_file, grep, search_replace, write. Docs only. No verify.ps1. No git commit.\n";
    ap += "PowerShell wrapper if you must run a shell: powershell.exe -NoProfile -ExecutionPolicy Bypass -Command \"...\"\n";
    apply_jobs.push(#{
        prompt: ap,
        label: "apply:" + c,
        capability_mode: "read-write",
        agent_type: "general-purpose",
        output_schema: apply_schema,
    });
}
let applied = parallel(apply_jobs);
let apply_blob = json_encode(applied);

// --- Verify ---
phase("Verify");
log("Hunt leftover stale documentation claims");
let ver_prompt = "";
ver_prompt += "Adversarially hunt leftover stale documentation. Use grep and read_file. Do not edit.\n";
ver_prompt += live_facts();
ver_prompt += rules();
ver_prompt += "Search md/html under docs/, client/docs/, CLAUDE.md, README.md, client/README.md.\n";
ver_prompt += "Stale if any of these still present as current fact:\n";
ver_prompt += "- Suggested first task / next remaining is Brief 06, 06b, packing seed, or live ComfyUI\n";
ver_prompt += "- HEAD or newest commit is c032c87 or 1565045\n";
ver_prompt += "- Coverage 84.34 / 61.34 presented as the unsolved live number\n";
ver_prompt += "- Until step 0.11 exits / twenty-three production files sit outside the include list (as current)\n";
ver_prompt += "- Phase P has never run / no Android build / assets/models does not exist (as current)\n";
ver_prompt += "- Briefs 01-05 as the live frontier\n";
ver_prompt += "- Wave 1 still current with Phase P unstarted\n";
ver_prompt += "- handoff-grok-build.md still exists if the plan was to merge it\n";
ver_prompt += "- Temp grok-design-doc scratch paths\n";
ver_prompt += "Ignore brochure/jill-review binaries. Ignore quoted historical change-log rows ONLY if clearly labeled historical and not in HANDOFF.\n";
ver_prompt += "Apply results:\n";
ver_prompt += apply_blob;
ver_prompt += "\nReturn stale_count, hits[{path,issue}], ok=true only if stale_count is 0 after inspection.\n";
let verified = agent(ver_prompt, #{
    label: "verify-stale",
    capability_mode: "read-only",
    agent_type: "explore",
    output_schema: verify_schema,
});

let stale_count = 0;
let hits_json = "[]";
let verify_ok = false;
if verified != () && verified.success && verified.output != () {
    if verified.output.stale_count != () { stale_count = verified.output.stale_count; }
    if verified.output.hits != () { hits_json = json_encode(verified.output.hits); }
    if verified.output.ok == true && stale_count == 0 { verify_ok = true; }
}

// --- Fix ---
phase("Fix");
if !verify_ok && stale_count > 0 {
    log("Fix remaining stale hits");
    let fixp = "";
    fixp += "Fix leftover stale documentation hits. Docs only. No commit.\n";
    fixp += live_facts();
    fixp += rules();
    fixp += "Hits JSON:\n";
    fixp += hits_json;
    fixp += "\nEdit only in-scope files. Protected files may be trimmed, not deleted. ";
    fixp += "After edits, grep the same stale phrases and confirm they are gone or clearly historical in the TDD change-log only.\n";
    let fixed = agent(fixp, #{
        label: "fix-stale",
        capability_mode: "read-write",
        agent_type: "general-purpose",
        output_schema: apply_schema,
    });
    if fixed != () && fixed.success {
        log("Fix agent returned");
    }
} else {
    log("No stale-fix pass required");
}

let report = "";
report += "# Docs refresh\n\n";
report += ops.summary;
report += "\n\nDeletes: ";
report += json_encode(deletes);
report += "\n\nVerify ok: ";
if verify_ok { report += "true"; } else { report += "false"; }
report += " stale_count=";
report += stale_count.to_string();
report += "\nHits: ";
report += hits_json;
report += "\nApply: ";
report += apply_blob;
let report_path = write_scratch_file("report.md", report);
complete(#{
    path: report_path,
    ops_path: ops_path,
    summary: ops.summary,
    verify_ok: verify_ok,
    stale_count: stale_count,
});
