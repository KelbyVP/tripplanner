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
import { existsSync } from "node:fs"

const require = createRequire(import.meta.url)
const root = repoRoot()
const vocab = require(join(root, "host/pb_hooks/vocabulary_pack.js"))
const timeline = require(join(root, "host/pb_hooks/timeline_pack.js"))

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
