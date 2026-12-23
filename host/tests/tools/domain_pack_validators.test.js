/**
 * The two Phase 2b pack validators, driven through every refusal.
 *
 * A pack validator is the only thing standing between a typo in curated data
 * and a wrong value shipping as vocabulary, so each refusal gets a case:
 * expected, edge, and error.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"
import {
  validatePack as validateVocabulary,
  HASH_KEYS as VOCAB_KEYS,
  defaultPaths as vocabularyPaths,
} from "../../tools/sync-vocabulary.mjs"
import {
  validatePack as validateTimeline,
  defaultPaths as timelinePaths,
} from "../../tools/sync-timeline.mjs"
import {
  validatePack as validateTaskPolicy,
  defaultPaths as taskPolicyPaths,
} from "../../tools/sync-task-policy.mjs"
import {
  validatePack as validateAttributes,
  defaultPaths as attributePaths,
} from "../../tools/sync-packing-attributes.mjs"
import {
  validatePack as validateScreenPanels,
  defaultPaths as screenPanelPaths,
} from "../../tools/sync-screen-panels.mjs"
import {
  validatePack as validatePortClimate,
  defaultPaths as portClimatePaths,
} from "../../tools/sync-port-climate.mjs"
import {
  validatePack as validatePortCoordinates,
  defaultPaths as portCoordinatePaths,
} from "../../tools/sync-port-coordinates.mjs"
import {
  validatePack as validatePortPhrases,
  defaultPaths as portPhrasePaths,
} from "../../tools/sync-port-phrases.mjs"
import { existsSync, readFileSync } from "node:fs"

const require = createRequire(import.meta.url)
const root = repoRoot()
const vocab = require(join(root, "host/pb_hooks/vocabulary_pack.js"))
const timeline = require(join(root, "host/pb_hooks/timeline_pack.js"))
const taskPolicy = require(join(root, "host/pb_hooks/task_policy_pack.js"))
const attributes = require(join(root, "host/pb_hooks/packing_attributes_pack.js"))

const clone = (value) => JSON.parse(JSON.stringify(value))

function issuesFor(validate, mutate, pack) {
  const copy = clone(pack)
  mutate(copy)
  return validate(copy).issues
}

describe("sync-vocabulary validatePack", () => {
  it("accepts the shipped pack (expected)", () => {
    const result = validateVocabulary(vocab)
    assert.deepEqual(result.issues, [])
    assert.equal(result.ok, true)
  })

  it("hashes every enumeration and both maps (expected)", () => {
    for (const key of [
      "day_kinds",
      "document_kinds",
      "default_watch",
      "task_state_status",
    ]) {
      assert.ok(VOCAB_KEYS.indexOf(key) >= 0, key + " is not hashed")
    }
  })

  it("refuses a missing pack (error)", () => {
    const result = validateVocabulary(null)
    assert.equal(result.ok, false)
    assert.deepEqual(result.issues, ["missing pack"])
  })

  it("refuses an empty or absent enumeration (error)", () => {
    assert.match(
      issuesFor(validateVocabulary, (p) => {
        p.day_kinds = []
      }, vocab).join("|"),
      /day_kinds is missing or empty/
    )
    assert.match(
      issuesFor(validateVocabulary, (p) => {
        delete p.exposure
      }, vocab).join("|"),
      /exposure is missing or empty/
    )
  })

  it("refuses a value that is not a non-empty string (edge)", () => {
    assert.match(
      issuesFor(validateVocabulary, (p) => {
        p.exposure = ["indoor", "", "mixed"]
      }, vocab).join("|"),
      /exposure holds a value that is not a non-empty string/
    )
    assert.match(
      issuesFor(validateVocabulary, (p) => {
        p.exposure = ["indoor", 4, "mixed"]
      }, vocab).join("|"),
      /exposure holds a value that is not a non-empty string/
    )
  })

  it("refuses a duplicated value (edge)", () => {
    assert.match(
      issuesFor(validateVocabulary, (p) => {
        p.exposure = ["indoor", "indoor", "mixed"]
      }, vocab).join("|"),
      /exposure lists indoor twice/
    )
  })

  it("refuses a partial or over-wide map (error)", () => {
    assert.match(
      issuesFor(validateVocabulary, (p) => {
        delete p.default_watch.visa
      }, vocab).join("|"),
      /default_watch has no entry for document_kinds value visa/
    )
    assert.match(
      issuesFor(validateVocabulary, (p) => {
        p.default_watch.selfie = [1]
      }, vocab).join("|"),
      /default_watch names selfie, which is not in document_kinds/
    )
    assert.match(
      issuesFor(validateVocabulary, (p) => {
        delete p.task_state_status
      }, vocab).join("|"),
      /task_state_status is missing/
    )
  })

  it("refuses watch offsets that are not whole days (error)", () => {
    for (const bad of [[], "x", [1.5], [-1], ["3"]]) {
      assert.match(
        issuesFor(validateVocabulary, (p) => {
          p.default_watch.visa = bad
        }, vocab).join("|"),
        /default_watch\.visa/
      )
    }
  })

  it("still reports a stray map key when its enumeration is gone (edge)", () => {
    // checkTotalMap reads an absent enumeration as an empty list, so the
    // "covers every value" half finds nothing and the "names nothing extra"
    // half reports every key. Both directions have to survive the other's
    // input being missing, or a pack that dropped an enumeration would pass.
    const out = issuesFor(validateVocabulary, (p) => {
      delete p.document_kinds
    }, vocab).join("|")
    assert.match(out, /document_kinds is missing or empty/)
    assert.match(out, /default_watch names passport, which is not in document_kinds/)
  })

  it("refuses a status outside task_statuses (error)", () => {
    assert.match(
      issuesFor(validateVocabulary, (p) => {
        p.task_state_status.due = "pending"
      }, vocab).join("|"),
      /task_state_status\.due is not one of task_statuses/
    )
    assert.match(
      issuesFor(validateVocabulary, (p) => {
        delete p.task_statuses
      }, vocab).join("|"),
      /task_statuses is missing or empty/
    )
  })
})

describe("sync-vocabulary Phase G tables (G.1, G.6)", () => {
  it("refuses a day kind with no flag row (error)", () => {
    assert.match(
      issuesFor(validateVocabulary, (p) => {
        delete p.day_kind_flags.rest
      }, vocab).join("|"),
      /day_kind_flags has no entry for day_kinds value rest/
    )
  })

  it("refuses a flag row for a kind no column can hold (error)", () => {
    assert.match(
      issuesFor(validateVocabulary, (p) => {
        p.day_kind_flags.bicycle = {
          label: "Cycling",
          is_moving: true,
          has_departure_deadline: false,
          spends_local_cash: true,
        }
      }, vocab).join("|"),
      /day_kind_flags names bicycle, which is not in day_kinds/
    )
  })

  it("refuses a row that is not a row, or has no label (edge)", () => {
    assert.match(
      issuesFor(validateVocabulary, (p) => {
        p.day_kind_flags.rest = ["moving"]
      }, vocab).join("|"),
      /day_kind_flags.rest is not a row/
    )
    assert.match(
      issuesFor(validateVocabulary, (p) => {
        p.day_kind_flags.rest = null
      }, vocab).join("|"),
      /day_kind_flags.rest is not a row/
    )
    assert.match(
      issuesFor(validateVocabulary, (p) => {
        p.day_kind_flags.rest.label = "   "
      }, vocab).join("|"),
      /day_kind_flags.rest has no label/
    )
  })

  it("refuses a flag that is not a boolean, and an undeclared key (edge)", () => {
    assert.match(
      issuesFor(validateVocabulary, (p) => {
        p.day_kind_flags.rest.is_moving = "no"
      }, vocab).join("|"),
      /day_kind_flags.rest has no boolean is_moving/
    )
    assert.match(
      issuesFor(validateVocabulary, (p) => {
        p.day_kind_flags.rest.spends_euros = true
      }, vocab).join("|"),
      /day_kind_flags.rest carries undeclared key spends_euros/
    )
  })

  it("refuses a gap day kind that is not a day kind (error)", () => {
    assert.match(
      issuesFor(validateVocabulary, (p) => {
        p.trip_kind_defaults.road.gap_day_kind = "hitchhike"
      }, vocab).join("|"),
      /trip_kind_defaults.road names a gap_day_kind that is not a day kind/
    )
    assert.match(
      issuesFor(validateVocabulary, (p) => {
        p.trip_kind_defaults.road = "drive"
      }, vocab).join("|"),
      /trip_kind_defaults.road is not a row/
    )
  })

  it("refuses a default trip kind that is not a trip kind (error)", () => {
    assert.match(
      issuesFor(validateVocabulary, (p) => {
        p.default_trip_kind = "expedition"
      }, vocab).join("|"),
      /default_trip_kind is not one of trip_kinds/
    )
  })

  it("hashes the Phase G tables too (boundary)", () => {
    for (const key of ["day_kind_flags", "trip_kind_defaults", "default_trip_kind"]) {
      assert.ok(VOCAB_KEYS.indexOf(key) >= 0, key + " is not hashed")
    }
  })
})

describe("sync-timeline validatePack", () => {
  it("accepts the shipped pack (expected)", () => {
    const result = validateTimeline(timeline)
    assert.deepEqual(result.issues, [])
    assert.equal(result.ok, true)
  })

  it("refuses a missing pack or a missing table (error)", () => {
    assert.deepEqual(validateTimeline(null).issues, ["missing pack"])
    assert.deepEqual(
      issuesFor(validateTimeline, (p) => {
        delete p.occasion_templates
      }, timeline),
      ["occasion_templates is missing"]
    )
  })

  it("refuses a day kind with no row - the S19 defect (error)", () => {
    assert.match(
      issuesFor(validateTimeline, (p) => {
        delete p.occasion_templates.rest
      }, timeline).join("|"),
      /occasion_templates has no row for day kind rest/
    )
  })

  it("refuses an empty list with no empty_reason, and allows one with (edge)", () => {
    assert.match(
      issuesFor(validateTimeline, (p) => {
        p.occasion_templates.rest.templates = []
      }, timeline).join("|"),
      /rest declares no occasions and gives no empty_reason/
    )
    assert.deepEqual(
      issuesFor(validateTimeline, (p) => {
        p.occasion_templates.rest = {
          templates: [],
          empty_reason: "measured: nobody plans one",
        }
      }, timeline),
      []
    )
  })

  it("refuses a templates value that is not a list (error)", () => {
    assert.match(
      issuesFor(validateTimeline, (p) => {
        p.occasion_templates.rest.templates = "no"
      }, timeline).join("|"),
      /rest\.templates is not a list/
    )
  })

  it("refuses a row that names no day kind (error)", () => {
    assert.match(
      issuesFor(validateTimeline, (p) => {
        p.occasion_templates.hike = { templates: [] }
      }, timeline).join("|"),
      /occasion_templates names hike, which is not a day kind/
    )
  })

  it("refuses a template with no id, a duplicate id, or a non-object (error)", () => {
    assert.match(
      issuesFor(validateTimeline, (p) => {
        delete p.occasion_templates.rest.templates[0].template_id
      }, timeline).join("|"),
      /rest\.\(no template_id\) has no template_id/
    )
    assert.match(
      issuesFor(validateTimeline, (p) => {
        p.occasion_templates.rest.templates[1].template_id = "rest.other"
      }, timeline).join("|"),
      /template_id rest\.other appears twice/
    )
    assert.match(
      issuesFor(validateTimeline, (p) => {
        p.occasion_templates.rest.templates = [null]
      }, timeline).join("|"),
      /is not an object/
    )
  })

  it("refuses a missing label or dress_code (edge)", () => {
    assert.match(
      issuesFor(validateTimeline, (p) => {
        p.occasion_templates.rest.templates[0].label = ""
      }, timeline).join("|"),
      /has no label/
    )
    assert.match(
      issuesFor(validateTimeline, (p) => {
        delete p.occasion_templates.rest.templates[0].dress_code
      }, timeline).join("|"),
      /has no dress_code/
    )
  })

  it("refuses a value the vocabulary pack does not declare (error)", () => {
    for (const field of ["kind", "exposure", "activity_level"]) {
      assert.match(
        issuesFor(validateTimeline, (p) => {
          p.occasion_templates.rest.templates[0][field] = "nope"
        }, timeline).join("|"),
        new RegExp(field + ' "nope" is not in the vocabulary pack')
      )
    }
  })

  it("refuses clock shapes and an end before the start (boundary)", () => {
    assert.match(
      issuesFor(validateTimeline, (p) => {
        p.occasion_templates.rest.templates[0].start = "9:00"
      }, timeline).join("|"),
      /start is not zero-padded HH:MM/
    )
    assert.match(
      issuesFor(validateTimeline, (p) => {
        p.occasion_templates.rest.templates[0].end = "24:00"
      }, timeline).join("|"),
      /end is not zero-padded HH:MM/
    )
    assert.match(
      issuesFor(validateTimeline, (p) => {
        p.occasion_templates.rest.templates[0].start = "16:00"
        p.occasion_templates.rest.templates[0].end = "16:00"
      }, timeline).join("|"),
      /start is not before end/
    )
  })

  it("refuses two templates that share the natural key (edge)", () => {
    // occasionDraftKey is dayId|kind|start, so these two would be one row.
    assert.match(
      issuesFor(validateTimeline, (p) => {
        const row = p.occasion_templates.rest.templates
        row[1].kind = row[0].kind
        row[1].start = row[0].start
      }, timeline).join("|"),
      /repeats the natural key rest\|/
    )
  })

  it("refuses a broken evening_dress block (error)", () => {
    assert.match(
      issuesFor(validateTimeline, (p) => {
        delete p.evening_dress
      }, timeline).join("|"),
      /evening_dress is missing/
    )
    assert.match(
      issuesFor(validateTimeline, (p) => {
        p.evening_dress.dress_code = ""
      }, timeline).join("|"),
      /evening_dress\.dress_code is missing/
    )
    assert.match(
      issuesFor(validateTimeline, (p) => {
        p.evening_dress.kinds = []
      }, timeline).join("|"),
      /evening_dress\.kinds is missing or empty/
    )
    assert.match(
      issuesFor(validateTimeline, (p) => {
        p.evening_dress.day_kinds = ["orbit"]
      }, timeline).join("|"),
      /evening_dress\.day_kinds names orbit/
    )
    assert.match(
      issuesFor(validateTimeline, (p) => {
        p.evening_dress.kinds = ["brunch"]
      }, timeline).join("|"),
      /evening_dress\.kinds names brunch/
    )
  })
})

describe("both sync tools resolve their own pair of files", () => {
  const cases = [
    ["vocabulary", vocabularyPaths, "VOCABULARY_PACK_JSON", "VOCABULARY_PACK_JS"],
    ["timeline", timelinePaths, "TIMELINE_PACK_JSON", "TIMELINE_PACK_JS"],
    ["task policy", taskPolicyPaths, "TASK_POLICY_JSON", "TASK_POLICY_JS"],
    ["packing attributes", attributePaths, "PACKING_ATTRIBUTES_JSON", "PACKING_ATTRIBUTES_JS"],
  ]

  for (const [name, paths, jsonEnv, jsEnv] of cases) {
    it(name + " points at files that exist (expected)", () => {
      const resolved = paths()
      assert.ok(existsSync(resolved.jsonPath), resolved.jsonPath)
      assert.ok(existsSync(resolved.jsPath), resolved.jsPath)
      assert.ok(resolved.jsonPath.endsWith(resolved.packVersion + ".json"))
    })

    it(name + " lets a test redirect both halves (edge)", () => {
      const saved = [process.env[jsonEnv], process.env[jsEnv]]
      process.env[jsonEnv] = "J"
      process.env[jsEnv] = "S"
      try {
        const resolved = paths()
        assert.equal(resolved.jsonPath, "J")
        assert.equal(resolved.jsPath, "S")
      } finally {
        for (const [i, key] of [jsonEnv, jsEnv].entries()) {
          if (saved[i] === undefined) delete process.env[key]
          else process.env[key] = saved[i]
        }
      }
    })
  }
})

describe("sync-task-policy validatePack", () => {
  const issues = (mutate) => issuesFor(validateTaskPolicy, mutate, taskPolicy)

  it("accepts the shipped pack (expected)", () => {
    const result = validateTaskPolicy(taskPolicy)
    assert.deepEqual(result.issues, [])
    assert.equal(result.ok, true)
  })

  it("refuses a missing pack or an empty policy list (error)", () => {
    assert.deepEqual(validateTaskPolicy(null).issues, ["missing pack"])
    assert.match(issues((p) => { p.policies = [] }).join("|"), /policies is missing or empty/)
    assert.match(issues((p) => { delete p.policies }).join("|"), /policies is missing or empty/)
  })

  it("refuses a missing default_source, which sourceFor needs (error)", () => {
    assert.match(
      issues((p) => { p.default_source = "" }).join("|"),
      /default_source is missing/
    )
  })

  it("refuses a row that is not an object, or has no id (error)", () => {
    assert.match(issues((p) => { p.policies[0] = null }).join("|"), /not an object/)
    assert.match(issues((p) => { delete p.policies[0].id }).join("|"), /has no id/)
  })

  it("refuses a duplicated id or token (edge)", () => {
    assert.match(
      issues((p) => { p.policies[1].id = p.policies[0].id }).join("|"),
      /appears twice/
    )
    assert.match(
      issues((p) => { p.policies[1].token = p.policies[0].token }).join("|"),
      /token .* appears twice/
    )
  })

  it("refuses a match that is neither prefix nor contains (error)", () => {
    assert.match(issues((p) => { p.policies[0].match = "regex" }).join("|"), /match must be/)
    assert.match(issues((p) => { delete p.policies[0].match }).join("|"), /match must be/)
  })

  it("refuses a missing token (error)", () => {
    assert.match(issues((p) => { p.policies[0].token = "" }).join("|"), /has no token/)
  })

  it("refuses a flag that is absent rather than false (edge)", () => {
    // An absent boolean is falsy, so a row that forgot scope_bound would read
    // as "not scope bound" and a cash order would be updated across a scope
    // boundary instead of recreated.
    for (const flag of ["stamps_document_on_confirm", "scope_bound"]) {
      assert.match(
        issues((p) => { delete p.policies[0][flag] }).join("|"),
        new RegExp("does not declare " + flag)
      )
      assert.match(
        issues((p) => { p.policies[0][flag] = "yes" }).join("|"),
        new RegExp("does not declare " + flag)
      )
    }
  })

  it("refuses a non-string source and a missing why (error)", () => {
    assert.match(issues((p) => { p.policies[0].source = 1 }).join("|"), /source must be a string/)
    assert.match(issues((p) => { p.policies[0].why = "short" }).join("|"), /has no real why/)
    assert.match(issues((p) => { delete p.policies[0].why }).join("|"), /has no real why/)
  })
})

describe("task policy lookups, at the edges", () => {
  const policy = require(join(root, "host/pb_hooks/reminders/task_policy_lib.js"))

  it("names the scope-bound namespace it matched (expected)", () => {
    assert.equal(policy.scopeBoundIdOf("trip:t1:cash_order"), "cash_order")
    assert.equal(policy.scopeBoundIdOf("trip:t1:checkin"), "")
    assert.equal(policy.scopeBoundIdOf(""), "")
  })

  it("returns every namespace a key matches, in pack order (edge)", () => {
    const both = policy.policiesFor("trip:t1:cash_order").map((row) => row.id)
    assert.deepEqual(both, ["trip", "cash_order"])
    assert.deepEqual(policy.policiesFor("watch:d1:1").map((r) => r.id), ["watch"])
    assert.deepEqual(policy.policiesFor("nothing"), [])
  })

  it("stamps its own pack version (expected)", () => {
    assert.equal(policy.PACK_VERSION, taskPolicy.pack_version)
  })
})

describe("sync-packing-attributes validatePack", () => {
  const issues = (mutate) => issuesFor(validateAttributes, mutate, attributes)

  it("accepts the shipped pack (expected)", () => {
    const result = validateAttributes(attributes)
    assert.deepEqual(result.issues, [])
    assert.equal(result.ok, true)
  })

  it("refuses a missing pack, layers or category table (error)", () => {
    assert.deepEqual(validateAttributes(null).issues, ["missing pack"])
    assert.match(issues((p) => { p.layers = [] }).join("|"), /layers is missing or empty/)
    assert.match(issues((p) => { delete p.category_defaults }).join("|"), /category_defaults is missing/)
    assert.match(issues((p) => { p.category_defaults = {} }).join("|"), /category_defaults is empty/)
  })

  it("refuses a category row that is not an object (error)", () => {
    assert.match(issues((p) => { p.category_defaults.shoe = null }).join("|"), /shoe is not an object/)
  })

  it("keeps formality 0 legal and rejects a fractional or absent one (boundary)", () => {
    // underwear and sleep carry formality 0, so the floor is 0, not 1.
    assert.deepEqual(issues((p) => { p.category_defaults.shoe.formality = 0 }), [])
    assert.match(issues((p) => { p.category_defaults.shoe.formality = 1.5 }).join("|"), /formality is not a whole/)
    assert.match(issues((p) => { delete p.category_defaults.shoe.formality }).join("|"), /formality is not a whole/)
    assert.match(issues((p) => { p.category_defaults.shoe.warmth = -1 }).join("|"), /warmth is not a whole/)
  })

  it("refuses a layer the pack does not declare (error)", () => {
    assert.match(
      issues((p) => { p.category_defaults.shoe.layer = "hover" }).join("|"),
      /layer "hover" is not a declared layer/
    )
  })

  it("refuses a dress code that could never be looked up (edge)", () => {
    // formalityOfDressCode trims and lowercases first, so " Evening" is dead.
    assert.match(issues((p) => { p.formality_map[" Evening"] = 3 }).join("|"), /is not trimmed and lowercase/)
    assert.match(issues((p) => { p.formality_map.casual = 0 }).join("|"), /maps to something that is not a formality/)
    assert.match(issues((p) => { p.formality_map = {} }).join("|"), /formality_map is empty/)
    assert.match(issues((p) => { delete p.formality_map }).join("|"), /formality_map is missing/)
  })

  it("refuses a layer-ok table that loses its fallback or names a ghost (error)", () => {
    assert.match(issues((p) => { delete p.formality_layer_ok["1"] }).join("|"), /no level 1, which is the fallback/)
    assert.match(issues((p) => { p.formality_layer_ok.high = ["shirt"] }).join("|"), /level high is not a number/)
    assert.match(issues((p) => { p.formality_layer_ok["2"] = [] }).join("|"), /level 2 lists no categories/)
    assert.match(issues((p) => { p.formality_layer_ok["2"] = "shirt" }).join("|"), /level 2 lists no categories/)
    assert.match(
      issues((p) => { p.formality_layer_ok["2"] = ["cape"] }).join("|"),
      /allows cape, which category_defaults does not declare/
    )
    assert.match(issues((p) => { delete p.formality_layer_ok }).join("|"), /formality_layer_ok is missing/)
  })

  it("refuses a quota variable list quota_lib cannot use (error)", () => {
    assert.match(issues((p) => { delete p.quota_variables }).join("|"), /quota_variables is missing or empty/)
    assert.match(issues((p) => { p.quota_variables = [] }).join("|"), /quota_variables is missing or empty/)
    assert.match(issues((p) => { p.quota_variables[0].id = "Port Days" }).join("|"), /is not a legal name/)
    assert.match(issues((p) => { delete p.quota_variables[0].id }).join("|"), /is not a legal name/)
    assert.match(issues((p) => { p.quota_variables[0] = null }).join("|"), /is not a legal name/)
    assert.match(
      issues((p) => { p.quota_variables[1].id = p.quota_variables[0].id }).join("|"),
      /appears twice/
    )
    assert.match(issues((p) => { p.quota_variables[0].why = "short" }).join("|"), /has no real why/)
    assert.match(issues((p) => { delete p.quota_variables[0].why }).join("|"), /has no real why/)
  })

  it("refuses a missing default (error)", () => {
    assert.match(issues((p) => { delete p.default_dress_formality }).join("|"), /default_dress_formality is missing/)
    assert.match(issues((p) => { p.default_item_formality = 0 }).join("|"), /default_item_formality is missing/)
  })

  it("refuses a stage-C constant the packing stages read (error)", () => {
    assert.equal(attributes.warmth_over_min, 5)
    assert.equal(attributes.hot_trip_high_c, 24)
    assert.equal(attributes.stage_c_max_iterations, 200)
    assert.equal(attributes.leave_out_warm_reason, "Too warm for this trip's highs.")
    assert.match(issues((p) => { delete p.warmth_over_min }).join("|"), /warmth_over_min is missing/)
    assert.match(issues((p) => { delete p.hot_trip_high_c }).join("|"), /hot_trip_high_c is missing/)
    assert.match(issues((p) => { p.stage_c_max_iterations = 0 }).join("|"), /stage_c_max_iterations is missing/)
    assert.match(issues((p) => { p.leave_out_warm_reason = "short" }).join("|"), /leave_out_warm_reason is missing/)
  })
})

describe("sync-screen-panels validatePack", () => {
  const panels = JSON.parse(readFileSync(screenPanelPaths().jsonPath, "utf8"))
  const issues = (mutate) => issuesFor(validateScreenPanels, mutate, panels)

  it("accepts the 16 shipped panels (expected)", () => {
    const result = validateScreenPanels(panels)
    assert.deepEqual(result.issues, [])
    assert.equal(result.ok, true)
    assert.equal(panels.panels.length, 16)
    assert.deepEqual(panels.panels[0], {
      short_px: 750,
      long_px: 1334,
      note: "iPhone 6, 7, 8, SE 2/3",
    })
    assert.deepEqual(panels.panels[15], {
      short_px: 2160,
      long_px: 3840,
      note: "a 4K desktop grab",
    })
  })

  it("refuses a missing pack and a short table (error)", () => {
    assert.deepEqual(validateScreenPanels(null).issues, ["missing pack"])
    assert.match(issues((p) => { p.panels = p.panels.slice(0, 2) }).join("|"), /fewer than the 16/)
    assert.match(issues((p) => { delete p.panels }).join("|"), /panels is missing or empty/)
  })

  it("refuses a long-side-first panel and a duplicate (boundary)", () => {
    assert.match(issues((p) => { p.panels[0].short_px = 2000 }).join("|"), /is not short-side first/)
    assert.match(issues((p) => { p.panels[1] = { ...p.panels[0] } }).join("|"), /is listed twice/)
    assert.match(issues((p) => { p.panels[0].note = "" }).join("|"), /has no note/)
  })
})

describe("sync-port-climate validatePack", () => {
  const climate = JSON.parse(readFileSync(portClimatePaths().jsonPath, "utf8"))
  const issues = (mutate) => issuesFor(validatePortClimate, mutate, climate)
  const halifax = () => climate.ports.find((port) => port.port_name === "Halifax")

  it("accepts the shipped ports and the Halifax packing-climate band (expected)", () => {
    const result = validatePortClimate(climate)
    assert.deepEqual(result.issues, [])
    assert.equal(result.ok, true)
    assert.equal(halifax().temp_min_c, 8)
    assert.equal(halifax().temp_max_c, 15)
    assert.equal(climate.layering_rules.warm_high_at_most_c, 15)
  })

  it("refuses a Halifax band that drifts off the packing climate (error)", () => {
    assert.match(
      issues((p) => {
        const row = p.ports.find((port) => port.port_name === "Halifax")
        row.temp_min_c = 5
        row.temp_max_c = 12
      }).join("|"),
      /does not match packing climate 2026-09-28 8\.\.15/
    )
    assert.match(issues((p) => { p.ports = p.ports.filter((port) => port.port_name !== "Halifax") }).join("|"), /Halifax is missing/)
  })

  it("refuses an inverted band and a missing default (boundary)", () => {
    assert.match(issues((p) => { p.ports[0].temp_min_c = 40 }).join("|"), /temp_min_c above temp_max_c/)
    assert.match(issues((p) => { delete p.default }).join("|"), /default band is missing/)
    assert.deepEqual(validatePortClimate(null).issues, ["missing pack"])
  })
})

describe("sync-port-coordinates validatePack", () => {
  const coordinates = JSON.parse(readFileSync(portCoordinatePaths().jsonPath, "utf8"))
  const issues = (mutate) => issuesFor(validatePortCoordinates, mutate, coordinates)

  it("accepts the voyage ports and the nine walk berths (expected)", () => {
    const result = validatePortCoordinates(coordinates)
    assert.deepEqual(result.issues, [])
    assert.equal(result.ok, true)
    assert.equal(coordinates.ports.length, 11)
    assert.equal(coordinates.ports[0].port_name, "New York")
    assert.equal(coordinates.ports[10].port_name, "Barcelona")
  })

  it("refuses a berth that drifts past 4 decimals (error)", () => {
    assert.match(
      issues((p) => {
        const row = p.ports.find((port) => port.port_name === "Halifax")
        row.lat = 44.64
      }).join("|"),
      /Halifax .*does not match walk berth/
    )
    assert.match(issues((p) => { p.ports = p.ports.filter((port) => port.port_name !== "Barcelona") }).join("|"), /Barcelona is missing/)
  })

  it("refuses a latitude past the pole and a missing pack (boundary)", () => {
    assert.match(issues((p) => { p.ports[0].lat = 91 }).join("|"), /lat is out of range/)
    assert.deepEqual(validatePortCoordinates(null).issues, ["missing pack"])
  })
})

describe("sync-port-phrases validatePack", () => {
  const phrases = JSON.parse(readFileSync(portPhrasePaths().jsonPath, "utf8"))

  it("keeps the four language tables (es, pt, fr, it) and French-only destinations so Nova Scotia defaults to English (expected)", () => {
    const result = validatePortPhrases(phrases)
    assert.deepEqual(result.issues, [])
    assert.equal(phrases.default_language, "en")
    assert.deepEqual(phrases.languages.map((language) => language.code), ["es", "pt", "fr", "it"])
    assert.deepEqual(phrases.languages[0].match, ["Barcelona", "Spain", "Motril", "Melilla", "Ibiza", "Palma"])
    const fr = phrases.languages.find((l) => l.code === "fr")
    assert.equal(fr.match.includes("Halifax"), false)
    assert.equal(fr.match.includes("Sydney NS"), false)
    assert.equal(fr.match.includes("Quebec"), true)
    assert.equal(fr.match.includes("France"), true)
    const itLang = phrases.languages.find((l) => l.code === "it")
    assert.ok(itLang.match.includes("Italy") && itLang.match.includes("Rome"))
    assert.equal(phrases.languages[0].phrases.length, 5)
    assert.equal(phrases.languages[1].phrases.length, 5)
    assert.equal(phrases.languages[2].phrases.length, 5)
    assert.equal(phrases.languages[3].phrases.length, 5)
  })

  it("refuses a short phrase table and a missing pack (error)", () => {
    const broken = JSON.parse(JSON.stringify(phrases))
    broken.languages[0].phrases = broken.languages[0].phrases.slice(0, 2)
    assert.match(validatePortPhrases(broken).issues.join("|"), /fewer than 5 phrases/)
    assert.deepEqual(validatePortPhrases(null).issues, ["missing pack"])
  })
})
