/**
 * Automated lock suite for docs/LOCKED_DECISIONS.md.
 *
 * Verifies both the durable decision ledger in docs/LOCKED_DECISIONS.md (every
 * required lock slug carries What Kelby ruled, Why, and Enforced by) and the
 * live code invariants backing each lock.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { existsSync, readFileSync } from "node:fs"
import { createRequire } from "node:module"
import { join } from "node:path"
import { repoRoot } from "./support/repo-root.js"
import { isHealthTrackerUrl, loadTopology } from "../tools/lib/pb-connect.mjs"

const require = createRequire(import.meta.url)
const root = repoRoot()
const ledgerPath = join(root, "docs/LOCKED_DECISIONS.md")

const REQUIRED_LOCKS = [
  "gemini_subscription_quota_only_zero_overage",
  "offline_first_network_in_host_only",
  "default_deny_personal_media_sharing",
  "no_silent_last_write_wins_conflicts",
  "never_touch_health_tracker_port_8090",
  "no_time_cutoffs_on_long_jobs",
]

function parseLocks(markdown) {
  const sections = new Map()
  const parts = String(markdown || "").split(/^## Lock:\s+/m)
  for (let i = 1; i < parts.length; i++) {
    const chunk = parts[i]
    const nl = chunk.indexOf("\n")
    const slug = (nl >= 0 ? chunk.slice(0, nl) : chunk).trim()
    const body = nl >= 0 ? chunk.slice(nl + 1) : ""
    sections.set(slug, body)
  }
  return sections
}

describe("LOCKED_DECISIONS ledger document", () => {
  it("exists and records every required lock in house format", () => {
    assert.equal(existsSync(ledgerPath), true, "docs/LOCKED_DECISIONS.md must exist")
    const text = readFileSync(ledgerPath, "utf8")
    const locks = parseLocks(text)
    for (const slug of REQUIRED_LOCKS) {
      assert.equal(locks.has(slug), true, `missing ## Lock: ${slug}`)
      const body = locks.get(slug)
      assert.match(body, /What Kelby ruled/i, `${slug} missing What Kelby ruled`)
      assert.match(body, /Why/i, `${slug} missing Why`)
      assert.match(body, /Enforced by/i, `${slug} missing Enforced by`)
    }
  })
})

describe("Live code invariants for LOCKED_DECISIONS", () => {
  it("gemini_subscription_quota_only_zero_overage: hard-locks allowPaidOverage=false and strips private data", () => {
    const askLib = require(join(root, "host/pb_hooks/routes/ask_lib.js"))
    const overageVerdict = askLib.evaluateGeminiBudget(
      { month: "2026-12", requests: 0, tokens: 0 },
      { allowPaidOverage: true, now: "2026-12-23T00:00:00Z" }
    )
    assert.equal(overageVerdict.ok, false)
    assert.equal(overageVerdict.reason, "paid_overage_forbidden")
    assert.equal(overageVerdict.allowPaidOverage, false)

    const capVerdict = askLib.evaluateGeminiBudget(
      { month: "2026-12", requests: 1500, tokens: 100 },
      { monthlyRequestCap: 1500, now: "2026-12-23T00:00:00Z" }
    )
    assert.equal(capVerdict.ok, false)
    assert.equal(capVerdict.reason, "monthly_request_cap_reached")

    const dirty = {
      place_name: "Halifax",
      country: "Canada",
      question: "Where do we board? Bearer secret-jwt-token",
      photos: ["private.jpg"],
      audio: "voice.m4a",
      video: "clip.mp4",
      base64: "data:image/jpeg;base64,AAAA",
      med_plans: [{ drug: "private" }],
      wardrobe: { item: "dress" },
      neckline: "v-neck",
      token: "raw-secret",
    }
    assert.ok(askLib.findForbiddenFields(dirty).length >= 5)
    const clean = askLib.sanitizePublicContext(dirty)
    for (const forbidden of [
      "photos",
      "audio",
      "video",
      "base64",
      "med_plans",
      "wardrobe",
      "neckline",
      "token",
    ]) {
      assert.equal(forbidden in clean, false, `${forbidden} leaked into sanitized context`)
    }
    assert.doesNotMatch(clean.question, /secret-jwt-token/)
  })

  it("offline_first_network_in_host_only: tp_forbid_network and ui-static.ps1 guard non-host targets", () => {
    const rootCmake = readFileSync(join(root, "CMakeLists.txt"), "utf8")
    const uiStatic = readFileSync(join(root, "tools/gates/ui-static.ps1"), "utf8")
    assert.match(rootCmake, /function\s*\(\s*tp_forbid_network\b/)
    assert.match(uiStatic, /PASS no-network/)
    assert.match(uiStatic, /\$cppHomes = @\("kit", "client", "features", "app"\)/)
  })

  it("default_deny_personal_media_sharing: memories stays T4 and published_media is T1", () => {
    const { RULES, TEMPLATE_OF } = require(join(root, "host/pb_hooks/collection_rules.js"))
    assert.equal(TEMPLATE_OF.memories, "T4")
    assert.equal(TEMPLATE_OF.share_proposals, "T4")
    assert.equal(TEMPLATE_OF.published_media, "T1")
    assert.match(RULES.T4.listRule, /created_by = @request\.auth\.id/)
    assert.match(RULES.T4.viewRule, /created_by = @request\.auth\.id/)
  })

  it("no_silent_last_write_wins_conflicts: conflicts is T6 with createRule=null and deleteRule=null", () => {
    const { RULES, TEMPLATE_OF } = require(join(root, "host/pb_hooks/collection_rules.js"))
    assert.equal(TEMPLATE_OF.conflicts, "T6")
    assert.equal(RULES.T6.createRule, null)
    assert.equal(RULES.T6.deleteRule, null)
  })

  it("never_touch_health_tracker_port_8090: topology separates 8090 from 8091 and refuses 8090", () => {
    const topo = loadTopology()
    assert.equal(topo.health_tracker_port, 8090)
    assert.equal(topo.tripplanner_port, 8091)
    assert.equal(isHealthTrackerUrl("http://127.0.0.1:8090", topo), true)
    assert.equal(isHealthTrackerUrl("http://100.102.12.105:8090/api/health", topo), true)
    assert.equal(isHealthTrackerUrl("http://100.102.12.105:8091", topo), false)
  })

  it("no_time_cutoffs_on_long_jobs: worker registrar defaults ExecutionTimeLimit to PT0S and watcher does not poll", () => {
    const registrar = readFileSync(join(root, "host/tools/register-asset-worker.ps1"), "utf8")
    const watchLib = readFileSync(join(root, "host/tools/asset-watch-lib.mjs"), "utf8")
    assert.match(registrar, /\[string\]\$ExecutionTimeLimit\s*=\s*"PT0S"/)
    assert.doesNotMatch(watchLib, /setInterval\s*\(/)
  })
})
