/**
 * Offline Escape caption batch. Calls llama3.2:3b via Ollama, then the
 * uniqueness gate (length, place opener, banned stems, collision).
 *
 *   node tools/generate-escape-captions.mjs
 *   node tools/generate-escape-captions.mjs --write
 */
import fs from "node:fs"
import path from "node:path"
import { fileURLToPath } from "node:url"
import { createRequire } from "node:module"
import { DAY_DEFS } from "../tests/fixtures/reference-trip-data.js"
import { DAYS_SPEC } from "../tests/caption/caption_fixture.js"
import { generate as ollamaGenerate } from "./caption-providers/ollama-local.mjs"
import {
  planCaptionExport,
  readExistingManifest,
  writeManifest,
  sha256Text,
} from "./export-caption-bundle-lib.mjs"

const require = createRequire(import.meta.url)
const root = path.join(path.dirname(fileURLToPath(import.meta.url)), "..")
const lib = require(path.join(root, "pb/pb_hooks/caption_lib.js"))
const voice = require(path.join(root, "pb/pb_hooks/caption_voice_pack.js"))
const climate = require(path.join(root, "pb/pb_hooks/packing_climate_pack.js"))

const TRIP_START = "2026-09-26"
const ATTEMPT_CAP = 24
const TIMEOUT_MS = 60000

function occasionsFor(fixture, date) {
  const fx = (fixture.days || []).find((d) => d.date === date)
  return ((fx && fx.occasions) || []).map((o, i) => ({
    id: String(i),
    title: o.name,
    start: o.time,
  }))
}

function contextFor(day, fixture) {
  return lib.deriveContext({
    row: day,
    tripStart: TRIP_START,
    siblingDays: DAY_DEFS,
    climate: (climate.by_date && climate.by_date[day.date]) || climate.default_band,
    occasions: occasionsFor(fixture, day.date),
  })
}

export async function generateDay(day, fixture, ledger, batchSalt, writer) {
  const ctx = contextFor(day, fixture)
  const key = "days:" + day.date
  let lastReasons = ["no attempt"]
  let lastRaw = ""
  const generateFn = writer || ollamaGenerate
  for (let attempt = 1; attempt <= ATTEMPT_CAP; attempt++) {
    const filled = lib.fillCaptionCreate(
      {
        subject_collection: "days",
        subject_id: day.date,
        role: "hero",
        date: day.date,
        kind: day.kind,
        port_name: day.port_name,
        country: day.country,
        attempt,
      },
      DAYS_SPEC,
      voice,
      ctx,
      ledger
    )
    if (!filled.ok) {
      return { ok: false, date: day.date, reasons: filled.errors, raw: "" }
    }
    const result = await generateFn({
      prompt: filled.prompt,
      seed: (Number(filled.seed) ^ Number(batchSalt || 0)) >>> 0,
      max_tokens: 24,
      stop: ["\n"],
      params: {
        timeout_ms: TIMEOUT_MS,
        temperature: Math.min(1.25, 0.7 + 0.08 * (attempt - 1)),
      },
    })
    lastRaw = result && result.text
    const gated = lib.uniquenessCheck(
      lastRaw,
      ledger,
      {
        voice: voice,
        placeTokens: ctx.place_tokens || [],
        foreignTokens: lib.foreignPlaceTokens(day, DAY_DEFS),
      },
      key
    )
    if (gated.ok) {
      return {
        ok: true,
        date: day.date,
        text: gated.text,
        attempt,
        raw: lastRaw,
        distinctive: ctx.distinctive,
        slot: ctx.slot,
      }
    }
    lastReasons = gated.reasons
    console.error(
      "retry " + day.date + " attempt " + attempt + " " + lastReasons.join(", ") + " raw=" + JSON.stringify(lastRaw)
    )
  }
  return {
    ok: false,
    date: day.date,
    reasons: lastReasons,
    raw: lastRaw,
    distinctive: ctx.distinctive,
    slot: ctx.slot,
  }
}

function reviewRows(rows) {
  const issues = []
  const ledger = []
  for (const row of rows) {
    const date = String(row.subject_key || "").replace(/^days:/, "")
    const day = DAY_DEFS.find((d) => d.date === date)
    const gated = lib.uniquenessCheck(
      row.text,
      ledger,
      {
        voice: voice,
        placeTokens: day ? lib.placeTokens(day, DAY_DEFS) : [],
        foreignTokens: day ? lib.foreignPlaceTokens(day, DAY_DEFS) : [],
      },
      row.subject_key
    )
    if (!gated.ok) {
      issues.push(row.subject_key + " " + (gated.reasons || []).join(", ") + " " + row.text)
    }
    ledger.push({
      subject_key: row.subject_key,
      text: row.text,
      status: "approved",
    })
  }
  return { ok: issues.length === 0, issues }
}

export async function generateEscapeCaptions(opts) {
  const options = opts || {}
  const generateDayFn =
    options.generateDay ||
    ((day, fixture, ledger) =>
      generateDay(day, fixture, ledger, options.batchSalt || 0, options.writer))
  const fxPath =
    options.fixturePath || path.join(root, "client", "fixtures", "escape_day6.json")
  const fixture = JSON.parse(fs.readFileSync(fxPath, "utf8"))
  const ledger = []
  const rows = []
  const failed = []
  for (const day of DAY_DEFS) {
    const got = await generateDayFn(day, fixture, ledger)
    if (!got.ok) {
      failed.push(got)
      continue
    }
    const subject_key = "days:" + day.date
    ledger.push({ subject_key, text: got.text, status: "approved" })
    rows.push({
      id: "ollama-" + day.date,
      subject_key,
      role: "hero",
      status: "approved",
      text: got.text,
      text_hash: sha256Text(got.text),
      attempt: got.attempt,
      distinctive: got.distinctive,
      slot: got.slot,
    })
  }
  if (failed.length) {
    return {
      ok: false,
      error:
        "failed " +
        failed
          .map((f) => f.date + " " + (f.reasons || []).join(", ") + " raw=" + JSON.stringify(f.raw))
          .join("; "),
      rows,
      failed,
    }
  }
  const reviewed = reviewRows(rows)
  if (!reviewed.ok) {
    return { ok: false, error: reviewed.issues.join("; "), rows, failed: [] }
  }
  const dest =
    options.destPath ||
    path.join(root, "client", "assets", "captions", "captions_manifest.json")
  const existing = readExistingManifest(dest)
  const plan = planCaptionExport({
    approved: rows,
    published: [],
    existingManifest: existing,
    todayUtc: options.todayUtc,
  })
  if (!plan.ok) {
    return { ok: false, error: (plan.issues || []).join("; "), rows, failed: [], plan }
  }
  if (options.write) writeManifest(dest, plan)
  return { ok: true, rows, plan, failed: [] }
}

export async function main(argv = process.argv, generateFn = generateEscapeCaptions, io = {}) {
  const write = argv.includes("--write")
  const streakFlag = argv.indexOf("--streak")
  const streak = streakFlag >= 0 ? Number(argv[streakFlag + 1]) : 0
  if (Number.isFinite(streak) && streak > 1) {
    let last = null
    for (let i = 1; i <= streak; i++) {
      const result = await generateFn({
        write: false,
        batchSalt: (i * 0x9e3779b9) >>> 0,
      })
      if (!result.ok) {
        console.error("FAIL streak " + i + "/" + streak + ": " + result.error)
        process.exit(1)
      }
      for (const row of result.rows) {
        console.log("streak " + i + "  " + row.subject_key.slice(5) + "  " + row.text)
      }
      console.log("ok streak " + i + "/" + streak)
      last = result
    }
    if (write) {
      const dest =
        io.destPath ||
        path.join(root, "client", "assets", "captions", "captions_manifest.json")
      writeManifest(dest, last.plan)
    }
    console.log(
      "ok " + last.rows.length + (write ? "  wrote " + last.plan.bundle_version : "  dry-run")
    )
    return
  }
  const result = await generateFn({ write })
  if (!result.ok) {
    console.error("FAIL generate-escape-captions: " + result.error)
    process.exit(1)
  }
  for (const row of result.rows) {
    console.log(row.subject_key.slice(5) + "  " + row.text)
  }
  console.log(
    "ok " +
      result.rows.length +
      (write ? "  wrote " + result.plan.bundle_version : "  dry-run")
  )
}

export function isMainModule(argv = process.argv, metaUrl = import.meta.url) {
  return Boolean(argv[1]) && path.resolve(argv[1]) === fileURLToPath(metaUrl)
}
if (isMainModule()) {
  main().catch((err) => {
    console.error(err)
    process.exit(1)
  })
}
