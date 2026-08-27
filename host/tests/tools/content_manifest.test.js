/**
 * Phase A depth 2 content manifest: per-collection row count and
 * sha256 of ids sorted. Pure hashing and parse helpers; live reads
 * go through an injected source so the suite never writes to :8091.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createHash } from "node:crypto"
import { mkdtempSync, readFileSync, rmSync } from "node:fs"
import { tmpdir } from "node:os"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import {
  hashSortedIds,
  collectionSnapshot,
  isContentCollection,
  refuseHealthTracker,
  parseManifestFlags,
  datedDocRelPath,
  isoDate,
  buildManifest,
  formatManifestMarkdown,
  parseManifestMarkdown,
  snapshotFromSource,
  pocketBaseSource,
  liveSourceFromEnv,
  runManifest,
  DEFAULT_OPERATOR,
  MANIFEST_HEADING_RE,
} from "../../tools/content-manifest-lib.mjs"
import { repoRoot } from "../support/repo-root.js"
import {
  main,
  cliMain,
  defaultStdout,
  defaultStderr,
} from "../../tools/content-manifest.mjs"

const root = repoRoot()

function sha(text) {
  return createHash("sha256").update(text, "utf8").digest("hex")
}

function fakeSource(rows) {
  return {
    url: "http://127.0.0.1:18091",
    async listCollections() {
      return Object.keys(rows).map((name) => ({ name, type: "base" }))
    },
    async listIds(name) {
      if (!Object.prototype.hasOwnProperty.call(rows, name)) {
        throw new Error("unknown collection " + name)
      }
      return rows[name]
    },
  }
}

describe("hashSortedIds", () => {
  it("hashes UTF-8 sorted ids joined by LF, order-independent (expected)", () => {
    assert.equal(hashSortedIds(["b", "a"]), sha("a\nb"))
    assert.equal(hashSortedIds(["a", "b"]), sha("a\nb"))
    assert.equal(hashSortedIds(["a"]), sha("a"))
  })

  it("hashes the empty list as sha256 of the empty string (edge)", () => {
    assert.equal(hashSortedIds([]), sha(""))
    assert.equal(
      hashSortedIds([]),
      "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"
    )
  })

  it("uses string sort, not numeric sort (boundary)", () => {
    assert.equal(hashSortedIds(["10", "2"]), sha("10\n2"))
    assert.equal(hashSortedIds([2, 10]), sha("10\n2"))
  })

  it("rejects a non-array (error)", () => {
    assert.throws(() => hashSortedIds(null), /ids must be an array/)
    assert.throws(() => hashSortedIds("a"), /ids must be an array/)
  })
})

describe("collectionSnapshot", () => {
  it("records count and the sorted-id hash (expected)", () => {
    const snap = collectionSnapshot("trips", ["b", "a"])
    assert.deepEqual(snap, {
      name: "trips",
      count: 2,
      ids_sha256: sha("a\nb"),
      growth: "pinned",
    })
  })

  it("stamps the growth class from the shared table (expected)", () => {
    assert.equal(collectionSnapshot("notice_log", ["a"]).growth, "append-only")
    assert.equal(collectionSnapshot("artworks", []).growth, "append-only")
    assert.equal(collectionSnapshot("captions", []).growth, "append-only")
    assert.equal(collectionSnapshot("tasks", ["a"]).growth, "pinned")
  })

  it("keeps a zero-row collection instead of omitting it (edge)", () => {
    const snap = collectionSnapshot("albums", [])
    assert.equal(snap.count, 0)
    assert.equal(snap.ids_sha256, sha(""))
  })

  it("rejects a missing name or non-array ids (error)", () => {
    assert.throws(() => collectionSnapshot("", ["a"]), /collection name required/)
    assert.throws(() => collectionSnapshot("trips", null), /ids must be an array/)
  })
})

describe("isContentCollection", () => {
  it("keeps base and auth collections (expected)", () => {
    assert.equal(isContentCollection({ name: "users", type: "auth" }), true)
    assert.equal(isContentCollection({ name: "trips", type: "base" }), true)
    assert.equal(isContentCollection({ name: "places" }), true)
  })

  it("drops system and view collections (edge)", () => {
    assert.equal(isContentCollection({ name: "_superusers", type: "auth" }), false)
    assert.equal(isContentCollection({ name: "v_days", type: "view" }), false)
  })

  it("drops null, empty, and non-object rows (boundary)", () => {
    assert.equal(isContentCollection(null), false)
    assert.equal(isContentCollection({ name: "" }), false)
    assert.equal(isContentCollection("trips"), false)
  })
})

describe("refuseHealthTracker", () => {
  it("allows the TripPlanner URL (expected)", () => {
    assert.equal(refuseHealthTracker("http://100.102.12.105:8091"), undefined)
    assert.equal(refuseHealthTracker("http://127.0.0.1:18091"), undefined)
  })

  it("refuses Health Tracker :8090 (error)", () => {
    assert.throws(
      () => refuseHealthTracker("http://127.0.0.1:8090"),
      /8090/
    )
    assert.throws(
      () => refuseHealthTracker("http://100.102.12.105:8090/"),
      /8090/
    )
  })

  it("fails closed without a URL (error)", () => {
    assert.throws(() => refuseHealthTracker(""), /TP_URL required/)
    assert.throws(() => refuseHealthTracker(null), /TP_URL required/)
  })
})

describe("parseManifestFlags and dated path", () => {
  it("defaults to dry-run with no flags (expected)", () => {
    assert.deepEqual(parseManifestFlags([]), {
      write: false,
      date: null,
      host: null,
      operator: null,
      depth: null,
    })
  })

  it("reads --write, --date, --host, --operator, --depth (expected)", () => {
    const flags = parseManifestFlags([
      "--write",
      "--date",
      "2026-08-21",
      "--host",
      "SERVER-2019",
      "--operator",
      "claude-code",
      "--depth",
      "4",
    ])
    assert.deepEqual(flags, {
      write: true,
      date: "2026-08-21",
      host: "SERVER-2019",
      operator: "claude-code",
      depth: 4,
    })
  })

  it("builds the dated docs/ path (expected)", () => {
    assert.equal(
      datedDocRelPath("2026-08-21"),
      "docs/phase-a-depth2-2026-08-21.md"
    )
  })

  it("formats a Date as YYYY-MM-DD UTC (edge)", () => {
    assert.equal(isoDate(new Date("2026-08-21T12:00:00Z")), "2026-08-21")
    assert.equal(isoDate("2026-08-21"), "2026-08-21")
  })

  it("rejects a missing flag value, unknown flag, or bad date (error)", () => {
    assert.throws(() => parseManifestFlags(["--date"]), /--date requires/)
    assert.throws(() => parseManifestFlags(["--host", "--write"]), /--host requires/)
    assert.throws(() => parseManifestFlags(["--operator"]), /--operator requires/)
    assert.throws(() => parseManifestFlags(["--depth"]), /--depth requires/)
    assert.throws(() => parseManifestFlags(["--nope"]), /unknown flag/)
    assert.throws(() => isoDate("21-08-2026"), /invalid date/)
    assert.throws(() => isoDate(new Date("not-a-date")), /invalid date/)
    assert.throws(() => datedDocRelPath("08/21/2026"), /invalid date/)
  })
})

describe("manifest markdown format", () => {
  const meta = {
    date: "2026-08-21",
    host: "SERVER-2019",
    operator: "grok-execute-plan",
    source: "live http://100.102.12.105:8091 (read-only)",
  }

  it("round-trips collection count and id hash (expected)", () => {
    const manifest = buildManifest(meta, [
      { name: "trips", ids: ["b", "a"] },
      { name: "albums", ids: [] },
    ])
    assert.deepEqual(
      manifest.collections.map((c) => c.name),
      ["albums", "trips"]
    )
    const md = formatManifestMarkdown(manifest)
    assert.match(md, /Phase A depth 2/)
    assert.match(md, /sha256 of ids sorted/)
    assert.match(md, /not contacted/)
    const parsed = parseManifestMarkdown(md)
    assert.equal(parsed.date, "2026-08-21")
    assert.equal(parsed.host, "SERVER-2019")
    assert.equal(parsed.operator, "grok-execute-plan")
    assert.equal(parsed.collections.length, 2)
    assert.equal(parsed.collections[0].name, "albums")
    assert.equal(parsed.collections[0].count, 0)
    assert.equal(parsed.collections[0].ids_sha256, sha(""))
    assert.equal(parsed.collections[1].name, "trips")
    assert.equal(parsed.collections[1].count, 2)
    assert.equal(parsed.collections[1].ids_sha256, sha("a\nb"))
  })

  it("fails closed on garbage, a missing table, or a bad row (error)", () => {
    assert.throws(() => parseManifestMarkdown(""), /content manifest/)
    assert.throws(
      () => parseManifestMarkdown("# Phase A depth 2 — content manifest — 2026-08-21\n"),
      /Collections/
    )
    assert.throws(
      () =>
        parseManifestMarkdown(
          "# Phase A depth 2 — content manifest — 2026-08-21\n\n## Collections\n\n| nope |\n"
        ),
      /Collections/
    )
    assert.throws(
      () =>
        parseManifestMarkdown(
          [
            "# Phase A depth 2 — content manifest — 2026-08-21",
            "",
            "## Collections",
            "",
            "| Collection | Rows | ids sha256 |",
            "|---|---|---|",
          ].join("\n")
        ),
      /Collections/
    )
    const crlf = formatManifestMarkdown(
      buildManifest(meta, [{ name: "trips", ids: ["a"] }])
    ).replace(/\n/g, "\r\n")
    assert.equal(parseManifestMarkdown(crlf).collections[0].name, "trips")
    const fromField = [
      "# Phase A depth 2 content manifest",
      "",
      "| Field | Value |",
      "|---|---|",
      "| Date | 2026-08-21 |",
      "",
      "## Collections",
      "",
      "| Collection | Rows | ids sha256 |",
      "|---|---|---|",
      "|  | 0 | " + sha("") + " |",
      "| trips |",
      "| trips | -1 | " + sha("a") + " |",
    ]
    assert.throws(() => parseManifestMarkdown(fromField.join("\n")), /integer/)
    fromField.pop()
    fromField.push("| trips | 1 | " + sha("a") + " |")
    const parsedField = parseManifestMarkdown(fromField.join("\n"))
    assert.equal(parsedField.date, "2026-08-21")
    assert.equal(parsedField.collections.length, 1)
    assert.throws(() => parseManifestMarkdown(null), /content manifest/)
    assert.throws(
      () =>
        parseManifestMarkdown(
          [
            "# Phase A depth 2 — content manifest — 2026-08-21",
            "",
            "## Collections",
            "",
            "| Collection | Rows | ids sha256 |",
            "|---|---|---|",
            "| trips | x | " + sha("a") + " |",
          ].join("\n")
        ),
      /integer/
    )
    assert.throws(
      () =>
        parseManifestMarkdown(
          [
            "# Phase A depth 2 — content manifest — 2026-08-21",
            "",
            "## Collections",
            "",
            "| Collection | Rows | ids sha256 |",
            "|---|---|---|",
            "| trips | 1 | not-a-hash |",
          ].join("\n")
        ),
      /sha256/
    )
  })

  it("accepts any Phase A depth number, not just depth 2 (expected)", () => {
    const depth3 = [
      "# Phase A depth 3 - content manifest - 2026-08-23",
      "",
      "## Collections",
      "",
      "| Collection | Rows | ids sha256 |",
      "|---|---|---|",
      "| trips | 1 | " + sha("a") + " |",
    ].join("\n")
    const parsed = parseManifestMarkdown(depth3)
    assert.equal(parsed.collections[0].name, "trips")
    assert.equal(parsed.collections[0].count, 1)

    const depth4 = depth3.replace("depth 3", "depth 4")
    const parsed4 = parseManifestMarkdown(depth4)
    assert.equal(parsed4.collections[0].name, "trips")

    const depth10 = depth3.replace("depth 3", "depth 10")
    const parsed10 = parseManifestMarkdown(depth10)
    assert.equal(parsed10.collections[0].name, "trips")
  })

  it("pins the committed :8091 snapshot, not a generator-only overwrite (expected)", () => {
    const dated = join(root, "docs/phase-a-depth2-2026-08-21.md")
    const live = parseManifestMarkdown(readFileSync(dated, "utf8"))
    const byName = Object.fromEntries(live.collections.map((row) => [row.name, row]))
    const emptyHash = sha("")
    assert.equal(live.date, "2026-08-21")
    assert.match(live.source, /100\.102\.12\.105:8091/)
    assert.equal(live.collections.length, 31)
    assert.equal(byName.packing_plans, undefined)
    assert.equal(byName.captions, undefined)
    assert.equal(byName.days.count, 17)
    assert.equal(byName.trips.count, 1)
    assert.equal(byName.travelers.count, 4)
    for (const row of live.collections) {
      assert.notEqual(
        row.ids_sha256,
        emptyHash,
        row.name + " looks like a zero-row generator overwrite"
      )
      assert.ok(row.count >= 1, row.name + " has no rows")
    }
  })

  it("rejects a snapshot whose count disagrees with ids (boundary)", () => {
    const agreed = buildManifest(meta, [
      { name: "trips", ids: ["a"], count: 1 },
    ])
    assert.equal(agreed.collections[0].count, 1)
    assert.throws(
      () =>
        buildManifest(meta, [{ name: "trips", ids: ["a"], count: 2 }]),
      /count/
    )
    assert.throws(() => buildManifest(meta, [{ ids: ["a"] }]), /name/)
    const fallback = buildManifest({ date: "2026-08-21" }, [
      { name: "trips", ids: ["a"] },
    ])
    assert.equal(fallback.host, "SERVER-2019")
    assert.equal(fallback.operator, "unattributed")
  })
})

describe("manifest depth is a parameter, not a constant", () => {
  it("mints a depth-3 manifest end to end (expected)", () => {
    const meta = {
      date: "2026-08-23",
      depth: 3,
      host: "SERVER-2019",
      operator: "claude-code",
      source: "live http://100.102.12.105:8091 (read-only)",
    }
    const manifest = buildManifest(meta, [{ name: "trips", ids: ["a"] }])
    assert.equal(manifest.depth, 3)
    const md = formatManifestMarkdown(manifest)
    assert.match(md, /^# Phase A depth 3/)
    assert.doesNotMatch(md, /Phase A depth 2\b/)
    const parsed = parseManifestMarkdown(md)
    assert.equal(parsed.date, "2026-08-23")
    assert.equal(parsed.collections[0].name, "trips")
    assert.equal(
      datedDocRelPath("2026-08-23", 3),
      "docs/phase-a-depth3-2026-08-23.md"
    )
  })

  it("defaults to depth 2 when no depth is given (expected)", () => {
    const manifest = buildManifest({ date: "2026-08-21" }, [
      { name: "trips", ids: ["a"] },
    ])
    assert.equal(manifest.depth, 2)
    assert.match(formatManifestMarkdown(manifest), /Phase A depth 2/)
    assert.equal(
      datedDocRelPath("2026-08-21"),
      "docs/phase-a-depth2-2026-08-21.md"
    )
  })

  it("rejects a non-integer or non-positive depth (error)", () => {
    assert.throws(
      () =>
        buildManifest({ date: "2026-08-21", depth: 0 }, [
          { name: "trips", ids: ["a"] },
        ]),
      /depth/
    )
    assert.throws(
      () =>
        buildManifest({ date: "2026-08-21", depth: 1.5 }, [
          { name: "trips", ids: ["a"] },
        ]),
      /depth/
    )
    assert.throws(
      () => formatManifestMarkdown({ date: "2026-08-21", depth: -1 }),
      /depth/
    )
    assert.throws(() => datedDocRelPath("2026-08-21", 0), /depth/)
  })

  it("runManifest mints a requested depth through options (expected)", async () => {
    const result = await runManifest({
      argv: [
        "--date",
        "2026-08-23",
        "--host",
        "SERVER-2019",
        "--operator",
        "claude-code",
      ],
      env: { TP_URL: "http://127.0.0.1:18091" },
      source: fakeSource({ trips: ["t1"] }),
      depth: 3,
    })
    assert.equal(result.manifest.depth, 3)
    assert.equal(result.rel, "docs/phase-a-depth3-2026-08-23.md")
    assert.match(result.markdown, /Phase A depth 3/)
  })

  it("a hyphenated heading date still parses (expected)", () => {
    const depth3 = [
      "# Phase A depth 3 - content manifest - 2026-08-23",
      "",
      "## Collections",
      "",
      "| Collection | Rows | ids sha256 |",
      "|---|---|---|",
      "| trips | 1 | " + sha("a") + " |",
    ].join("\n")
    const parsed = parseManifestMarkdown(depth3)
    assert.equal(parsed.date, "2026-08-23")
  })

  it("still rejects a non-manifest document regardless of depth wording (error)", () => {
    assert.throws(
      () => parseManifestMarkdown("# Just a doc\n\nNo heading shape here.\n"),
      /content manifest/
    )
  })
})

describe("--depth reaches the CLI", () => {
  const env = { TP_URL: "http://127.0.0.1:18091" }

  it("mints the requested depth in heading and path (expected)", async () => {
    const result = await runManifest({
      argv: [
        "--date",
        "2026-08-25",
        "--operator",
        "claude-code",
        "--depth",
        "4",
      ],
      env,
      source: fakeSource({ trips: ["t1"] }),
    })
    assert.equal(result.manifest.depth, 4)
    assert.equal(result.rel, "docs/phase-a-depth4-2026-08-25.md")
    assert.match(result.markdown, /^# Phase A depth 4/)
    assert.doesNotMatch(result.markdown, /Phase A depth 2\b/)
  })

  it("--write lands the file at the requested depth (expected)", async () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-manifest-depth-"))
    try {
      const result = await runManifest({
        argv: [
          "--write",
          "--date",
          "2026-08-25",
          "--operator",
          "claude-code",
          "--depth",
          "5",
        ],
        env,
        source: fakeSource({ trips: ["t1"] }),
        cwd: dir,
        mkdir: true,
      })
      assert.equal(result.wrote, true)
      assert.equal(result.path, join(dir, "docs/phase-a-depth5-2026-08-25.md"))
      const parsed = parseManifestMarkdown(readFileSync(result.path, "utf8"))
      assert.equal(parsed.depth, 5)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("the flag beats an options depth (boundary)", async () => {
    const result = await runManifest({
      argv: ["--date", "2026-08-25", "--operator", "claude-code", "--depth", "6"],
      env,
      source: fakeSource({ trips: ["t1"] }),
      depth: 3,
    })
    assert.equal(result.manifest.depth, 6)
  })

  it("rejects a depth that is not an integer >= 1 (error)", async () => {
    assert.throws(() => parseManifestFlags(["--depth", "0"]), /depth/)
    assert.throws(() => parseManifestFlags(["--depth", "-1"]), /depth/)
    assert.throws(() => parseManifestFlags(["--depth", "1.5"]), /depth/)
    assert.throws(() => parseManifestFlags(["--depth", "three"]), /depth/)
    assert.throws(() => parseManifestFlags(["--depth", ""]), /depth/)
  })

  it("round-trips every depth through heading and parser (boundary)", () => {
    for (const depth of [1, 2, 3, 4, 9, 10, 11, 42, 100]) {
      const md = formatManifestMarkdown(
        buildManifest(
          { date: "2026-08-25", depth, operator: "claude-code" },
          [{ name: "trips", ids: ["a"] }]
        )
      )
      const heading = MANIFEST_HEADING_RE.exec(md)
      assert.ok(heading, "depth " + depth + " heading unmatched")
      assert.equal(Number(heading[1]), depth)
      assert.equal(parseManifestMarkdown(md).depth, depth)
      assert.equal(
        datedDocRelPath("2026-08-25", depth),
        "docs/phase-a-depth" + depth + "-2026-08-25.md"
      )
    }
  })
})

describe("operator provenance is not defaulted to a past operator", () => {
  const env = { TP_URL: "http://127.0.0.1:18091" }

  it("names no specific operator in its fallback (expected)", () => {
    assert.equal(DEFAULT_OPERATOR, "unattributed")
    assert.doesNotMatch(DEFAULT_OPERATOR, /grok/)
  })

  it("refuses to write a manifest with no named operator (error)", async () => {
    await assert.rejects(
      () =>
        runManifest({
          argv: ["--write", "--date", "2026-08-25"],
          env,
          source: fakeSource({ trips: ["t1"] }),
          writeFile() {
            throw new Error("must not write")
          },
        }),
      /--operator/
    )
  })

  it("a dry run without --operator says unattributed (edge)", async () => {
    const result = await runManifest({
      argv: ["--date", "2026-08-25"],
      env,
      source: fakeSource({ trips: ["t1"] }),
    })
    assert.equal(result.manifest.operator, "unattributed")
    assert.match(result.markdown, /\| Operator \| unattributed \|/)
    assert.doesNotMatch(result.markdown, /grok-execute-plan/)
  })

  it("an options operator satisfies --write without the flag (boundary)", async () => {
    let wrote = 0
    const result = await runManifest({
      argv: ["--write", "--date", "2026-08-25"],
      env,
      source: fakeSource({ trips: ["t1"] }),
      operator: "claude-code",
      writeFile() {
        wrote += 1
      },
    })
    assert.equal(wrote, 1)
    assert.equal(result.manifest.operator, "claude-code")
  })
})

describe("snapshotFromSource", () => {
  it("snapshots injected collections without talking to PocketBase (expected)", async () => {
    const snaps = await snapshotFromSource(
      fakeSource({
        trips: ["b", "a"],
        _superusers: ["sys"],
      })
    )
    const names = snaps.map((s) => s.name)
    assert.deepEqual(names, ["trips"])
    assert.equal(snaps[0].count, 2)
    assert.equal(snaps[0].ids_sha256, sha("a\nb"))
  })

  it("filters views even when the source listed them (edge)", async () => {
    const source = {
      async listCollections() {
        return [
          { name: "days", type: "base" },
          { name: "v_days", type: "view" },
        ]
      },
      async listIds(name) {
        return name === "days" ? ["d1"] : ["should-not-run"]
      },
    }
    const snaps = await snapshotFromSource(source)
    assert.deepEqual(snaps.map((s) => s.name), ["days"])
  })

  it("fails closed without a live source (error)", async () => {
    await assert.rejects(() => snapshotFromSource(null), /live source required/)
    await assert.rejects(
      () => snapshotFromSource({}),
      /listCollections/
    )
    await assert.rejects(
      () =>
        snapshotFromSource({
          async listCollections() {
            return [{ name: "trips", type: "base" }]
          },
        }),
      /listIds/
    )
    await assert.rejects(
      () =>
        snapshotFromSource({
          async listCollections() {
            return { name: "trips" }
          },
          async listIds() {
            return []
          },
        }),
      /list/
    )
    await assert.rejects(
      () =>
        snapshotFromSource({
          async listCollections() {
            return [{ name: "trips", type: "base" }]
          },
          async listIds() {
            return "t1"
          },
        }),
      /not a list/
    )
  })

  it("fails closed when a row has no id or the list is empty of content (error)", async () => {
    await assert.rejects(
      () =>
        snapshotFromSource({
          async listCollections() {
            return [{ name: "trips", type: "base" }]
          },
          async listIds() {
            return [{ title: "no-id" }]
          },
        }),
      /missing id/
    )
    await assert.rejects(
      () =>
        snapshotFromSource({
          async listCollections() {
            return [{ name: "_superusers", type: "auth" }]
          },
          async listIds() {
            return ["x"]
          },
        }),
      /no content collections/
    )
  })
})

describe("pocketBaseSource and liveSourceFromEnv", () => {
  it("reads ids through the PocketBase client shape (expected)", async () => {
    const pb = {
      url: "http://127.0.0.1:18091",
      collections: {
        async getFullList() {
          return [
            { name: "_superusers", type: "auth" },
            { name: "trips", type: "base" },
          ]
        },
      },
      collection(name) {
        return {
          async getFullList() {
            if (name !== "trips") throw new Error("unexpected " + name)
            return [{ id: "b" }, { id: "a" }]
          },
        }
      },
    }
    const snaps = await snapshotFromSource(pocketBaseSource(pb))
    assert.equal(snaps.length, 1)
    assert.equal(snaps[0].ids_sha256, sha("a\nb"))
  })

  it("connects from env with an injected constructor (expected)", async () => {
    const env = {
      TP_URL: "http://127.0.0.1:18091",
      TP_ADMIN_EMAIL: "a@b.c",
      TP_ADMIN_PASSWORD: "p",
    }
    const source = await liveSourceFromEnv(env, null, async () => ({
      url: env.TP_URL,
      collections: {
        async getFullList() {
          return [{ name: "places", type: "base" }]
        },
      },
      collection() {
        return {
          async getFullList() {
            return []
          },
        }
      },
    }))
    const snaps = await snapshotFromSource(source)
    assert.equal(snaps[0].name, "places")
    assert.equal(snaps[0].count, 0)
  })

  it("rejects a client that cannot list collections or ids (error)", async () => {
    assert.throws(() => pocketBaseSource(null), /live source required/)
    await assert.rejects(
      () => snapshotFromSource(pocketBaseSource({})),
      /listCollections unavailable/
    )
    await assert.rejects(
      () =>
        snapshotFromSource(
          pocketBaseSource({
            collections: { async getFullList() { return [{ name: "trips", type: "base" }] } },
          })
        ),
      /collection\(\) unavailable/
    )
    await assert.rejects(
      () =>
        snapshotFromSource(
          pocketBaseSource({
            collections: { async getFullList() { return [{ name: "trips", type: "base" }] } },
            collection() {
              return {}
            },
          })
        ),
      /getFullList unavailable/
    )
    await assert.rejects(
      () =>
        snapshotFromSource(
          pocketBaseSource({
            collections: { async getFullList() { return [{ name: "trips", type: "base" }] } },
            collection() {
              return { async getFullList() { return { id: "t1" } } }
            },
          })
        ),
      /not a list/
    )
  })

  it("refuses :8090 and missing env before any client call (error)", async () => {
    let called = 0
    const connect = async () => {
      called += 1
      return {}
    }
    await assert.rejects(() => liveSourceFromEnv({}, null, connect), /TP_URL/)
    await assert.rejects(
      () =>
        liveSourceFromEnv(
          {
            TP_URL: "http://127.0.0.1:8090",
            TP_ADMIN_EMAIL: "a@b.c",
            TP_ADMIN_PASSWORD: "p",
          },
          null,
          connect
        ),
      /8090/
    )
    assert.equal(called, 0)
  })
})

describe("runManifest", () => {
  const source = fakeSource({ trips: ["t1"], scopes: ["s1"] })
  const metaArgv = [
    "--date",
    "2026-08-21",
    "--host",
    "SERVER-2019",
    "--operator",
    "grok-execute-plan",
  ]

  it("returns markdown without writing unless --write (expected)", async () => {
    let wrote = 0
    const result = await runManifest({
      argv: metaArgv,
      env: { TP_URL: "http://127.0.0.1:18091" },
      source,
      writeFile() {
        wrote += 1
      },
    })
    assert.equal(result.ok, true)
    assert.equal(result.wrote, false)
    assert.equal(wrote, 0)
    assert.match(result.markdown, /\| trips \| 1 \|/)
    assert.equal(result.rel, "docs/phase-a-depth2-2026-08-21.md")
    assert.match(result.path, /phase-a-depth2-2026-08-21\.md/)
  })

  it("writes the dated docs/ file when --write is set (expected)", async () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-manifest-"))
    const written = {}
    try {
      const result = await runManifest({
        argv: ["--write", ...metaArgv],
        env: { TP_URL: "http://127.0.0.1:18091" },
        source,
        cwd: dir,
        writeFile(path, text) {
          written.path = path
          written.text = text
        },
      })
      assert.equal(result.ok, true)
      assert.equal(result.wrote, true)
      assert.equal(written.path, join(dir, "docs/phase-a-depth2-2026-08-21.md"))
      const parsed = parseManifestMarkdown(written.text)
      assert.equal(parsed.collections.length, 2)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("uses the real writeFile against a temp cwd (edge)", async () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-manifest-fs-"))
    try {
      const result = await runManifest({
        argv: ["--write", ...metaArgv],
        env: { TP_URL: "http://127.0.0.1:18091" },
        source,
        cwd: dir,
        mkdir: true,
      })
      const text = readFileSync(result.path, "utf8")
      assert.match(text, /Phase A depth 2/)
      assert.equal(parseManifestMarkdown(text).date, "2026-08-21")
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("builds a source through connect when none is injected (expected)", async () => {
    const result = await runManifest({
      argv: ["--date", "2026-08-21"],
      env: {
        TP_URL: "http://127.0.0.1:18091",
        TP_ADMIN_EMAIL: "a@b.c",
        TP_ADMIN_PASSWORD: "p",
      },
      connect: async () => ({
        baseUrl: "http://127.0.0.1:18091",
        collections: {
          async getFullList() {
            return [{ name: "users", type: "auth" }]
          },
        },
        collection() {
          return {
            async getFullList() {
              return [{ id: "u1" }]
            },
          }
        },
      }),
    })
    assert.equal(result.manifest.collections[0].name, "users")
    assert.equal(result.manifest.collections[0].count, 1)
  })

  it("uses now, host, and operator fallbacks (edge)", async () => {
    const result = await runManifest({
      argv: [],
      env: { TP_URL: "http://127.0.0.1:18091" },
      source: { async listCollections() { return [{ name: "trips", type: "base" }] }, async listIds() { return ["t1"] } },
      now: new Date("2026-08-21T12:00:00Z"),
      host: "SERVER-2019",
      operator: "grok-execute-plan",
    })
    assert.equal(result.manifest.date, "2026-08-21")
    assert.equal(result.manifest.host, "SERVER-2019")
    assert.match(result.markdown, /live `http:\/\/127\.0\.0\.1:18091`/)
  })

  it("connects through PocketBaseCtor and default liveSourceFromEnv (error)", async () => {
    function FakePb(url) {
      this.url = url
      this.autoCancellation = () => {}
      this.collection = () => ({
        authWithPassword: async () => {},
      })
    }
    await assert.rejects(
      () =>
        runManifest({
          argv: ["--date", "2026-08-21"],
          env: {
            TP_URL: "http://127.0.0.1:18091",
            TP_ADMIN_EMAIL: "a@b.c",
            TP_ADMIN_PASSWORD: "p",
          },
          PocketBaseCtor: FakePb,
        }),
      /listCollections/
    )
    await assert.rejects(
      () =>
        runManifest({
          argv: ["--date", "2026-08-21"],
          env: {
            TP_URL: "http://127.0.0.1:1",
            TP_ADMIN_EMAIL: "a@b.c",
            TP_ADMIN_PASSWORD: "p",
          },
        }),
      /./
    )
    await assert.rejects(() => liveSourceFromEnv(undefined), /TP_URL/)
    assert.deepEqual(parseManifestFlags(null), {
      write: false,
      date: null,
      host: null,
      operator: null,
      depth: null,
    })
    assert.throws(() => collectionSnapshot(1, []), /collection name required/)
    assert.throws(() => formatManifestMarkdown({}), /invalid date/)
    assert.deepEqual(buildManifest({ date: "2026-08-21" }, null).collections, [])
  })

  it("fails closed without a source and without env (error)", async () => {
    await assert.rejects(
      () =>
        runManifest({
          argv: [],
          env: {},
        }),
      /TP_URL required|live source required/
    )
  })

  it("refuses :8090 even when a source is injected (error)", async () => {
    await assert.rejects(
      () =>
        runManifest({
          argv: [],
          env: { TP_URL: "http://127.0.0.1:8090" },
          source,
        }),
      /8090/
    )
  })

  it("covers env, date, and PocketBase fallbacks (boundary)", async () => {
    const result = await runManifest({
      argv: [],
      env: { TP_URL: "http://127.0.0.1:18091" },
      source: fakeSource({ trips: ["t1"] }),
    })
    assert.match(result.manifest.date, /^\d{4}-\d{2}-\d{2}$/)
    assert.equal(result.manifest.host, "SERVER-2019")
    assert.equal(result.manifest.operator, "unattributed")
    assert.equal(isoDate(0), "1970-01-01")
    assert.throws(
      () => formatManifestMarkdown(),
      /invalid date/
    )
    const formatted = formatManifestMarkdown({
      date: "2026-08-21",
      host: "",
      operator: "",
      source: null,
      collections: null,
    })
    assert.match(formatted, /SERVER-2019/)
    await assert.rejects(
      () =>
        snapshotFromSource({
          async listCollections() {
            return [{ name: "trips", type: "base" }]
          },
          async listIds() {
            return ["ok", "", { id: "x" }]
          },
        }),
      /missing id/
    )
    await assert.rejects(
      () =>
        snapshotFromSource(
          pocketBaseSource({
            collections: {
              async getFullList() {
                return [{ name: "trips", type: "base" }]
              },
            },
            collection() {
              return null
            },
          })
        ),
      /getFullList unavailable/
    )
  })

  it("surfaces a flag error instead of inventing a snapshot (error)", async () => {
    await assert.rejects(
      () =>
        runManifest({
          argv: ["--date"],
          env: { TP_URL: "http://127.0.0.1:18091" },
          source,
        }),
      /--date requires/
    )
  })
})

describe("content-manifest CLI", () => {
  it("main() delegates to runManifest with injected deps (expected)", async () => {
    const result = await main({
      argv: ["--date", "2026-08-21"],
      env: { TP_URL: "http://127.0.0.1:18091" },
      source: fakeSource({ days: ["d1"] }),
      writeFile() {
        throw new Error("should not write")
      },
    })
    assert.equal(result.ok, true)
    assert.equal(result.wrote, false)
    assert.match(result.markdown, /\| days \| 1 \|/)
  })

  it("cliMain prints markdown and a write path (edge)", async () => {
    const out = []
    const err = []
    const result = await cliMain({
      argv: ["--write", "--date", "2026-08-21", "--operator", "claude-code"],
      env: { TP_URL: "http://127.0.0.1:18091" },
      source: fakeSource({ days: ["d1"] }),
      cwd: join(tmpdir(), "tp-manifest-cli"),
      writeFile() {},
      stdout: (t) => out.push(t),
      stderr: (t) => err.push(t),
    })
    assert.equal(result.wrote, true)
    assert.match(out[0], /Phase A depth 2/)
    assert.match(err[0], /wrote /)
  })

  it("cliMain prints markdown only when dry-run (boundary)", async () => {
    const out = []
    const err = []
    await cliMain({
      argv: ["--date", "2026-08-21"],
      env: { TP_URL: "http://127.0.0.1:18091" },
      source: fakeSource({ days: ["d1"] }),
      stdout: (t) => out.push(t),
      stderr: (t) => err.push(t),
    })
    assert.equal(out.length, 1)
    assert.equal(err.length, 0)
  })

  it("default stdout/stderr write to process streams (edge)", async () => {
    const origOut = process.stdout.write
    const origErr = process.stderr.write
    const writes = []
    process.stdout.write = (t) => {
      writes.push(["out", String(t)])
      return true
    }
    process.stderr.write = (t) => {
      writes.push(["err", String(t)])
      return true
    }
    try {
      defaultStdout("md")
      defaultStderr("wrote x")
      await cliMain({
        argv: ["--write", "--date", "2026-08-21", "--operator", "claude-code"],
        env: { TP_URL: "http://127.0.0.1:18091" },
        source: fakeSource({ days: ["d1"] }),
        writeFile() {},
      })
    } finally {
      process.stdout.write = origOut
      process.stderr.write = origErr
    }
    assert.ok(writes.some((w) => w[0] === "out" && /Phase A depth 2/.test(w[1])))
    assert.ok(writes.some((w) => w[0] === "err" && /wrote /.test(w[1])))
  })
})

describe("manifest growth column", () => {
  const meta = { date: "2026-08-23", depth: 3 }

  it("formatManifestMarkdown emits the Growth column (expected)", () => {
    const manifest = buildManifest(meta, [
      { name: "trips", ids: ["t1"] },
      { name: "notice_log", ids: ["n1", "n2"] },
    ])
    const md = formatManifestMarkdown(manifest)
    assert.match(md, /\| Collection \| Rows \| ids sha256 \| Growth \|/)
    assert.match(md, /\|---\|---\|---\|---\|/)
    assert.match(md, /\| trips \| 1 \| `[0-9a-f]{64}` \| pinned \|/)
    assert.match(md, /\| notice_log \| 2 \| `[0-9a-f]{64}` \| append-only \|/)
    // No Baseline cutoff row: the baseline prefix is the manifest's own row
    // count, read oldest-first, so no capture instant has to be stamped.
    assert.ok(!/Baseline cutoff/.test(md))
  })

  it("parseManifestMarkdown round-trips the growth class (expected)", () => {
    const manifest = buildManifest(meta, [
      { name: "trips", ids: ["t1"] },
      { name: "notice_log", ids: ["n1"] },
      { name: "artworks", ids: [] },
      { name: "captions", ids: [] },
    ])
    const parsed = parseManifestMarkdown(formatManifestMarkdown(manifest))
    const byName = {}
    for (const c of parsed.collections) byName[c.name] = c
    assert.equal(byName.trips.growth, "pinned")
    assert.equal(byName.notice_log.growth, "append-only")
    assert.equal(byName.artworks.growth, "append-only")
    assert.equal(byName.captions.growth, "append-only")
    assert.equal(parsed.cutoff, undefined)
  })

  it("parseManifestMarkdown defaults a legacy 3-column row to pinned (edge)", () => {
    const parsed = parseManifestMarkdown(
      [
        "# Phase A depth 2 - content manifest - 2026-08-21",
        "",
        "## Collections",
        "",
        "| Collection | Rows | ids sha256 |",
        "|---|---|---|",
        "| notice_log | 1 | `" + sha("n1") + "` |",
        "",
      ].join("\n")
    )
    assert.equal(parsed.collections[0].growth, "pinned")
  })
})
