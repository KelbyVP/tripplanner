/**
 * Offline Escape caption batch. Calls llama3.2:3b via Ollama, then the
 * uniqueness gate (length, place opener, banned stems, collision).
 *
 *   node host/tools/generate-escape-captions.mjs
 *   node host/tools/generate-escape-captions.mjs --write
 */
import fs from "node:fs"
import path from "node:path"
import { fileURLToPath } from "node:url"
import {
  captionLib as lib,
  catalog,
  voicePack as voice,
  climatePack as climate,
} from "./caption-hooks.mjs"
import { DAY_DEFS } from "../../kit/data/trips/reference-trip-data.js"

const DAYS_SPEC = catalog.CAPTION_OF.days
import { generate as ollamaGenerate } from "./caption-providers/ollama-local.mjs"
import { repoRoot } from "./lib/repo-root.mjs"
import {
  captionManifestPath,
  planCaptionExport,
  publishCaptionPlan,
  readExistingManifest,
  sha256Text,
} from "./export-caption-bundle-lib.mjs"

const root = repoRoot()

/** A write into the shipped bundle is the exporter's job. */
export function clientAssetWrite(dest, rootDir = root) {
  if (!dest) return { ok: false, error: "refusing a write under client/assets" }
  const abs = path.resolve(dest)
  const banned = path.resolve(rootDir, "client", "assets")
  if (abs === banned || abs.startsWith(banned + path.sep)) {
    return { ok: false, error: "refusing a write under client/assets" }
  }
  return { ok: true }
}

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
        place_name: day.place_name,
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
    const model = voice.model_params
    const result = await generateFn({
      prompt: filled.prompt,
      seed: (Number(filled.seed) ^ Number(batchSalt || 0)) >>> 0,
      max_tokens: model.max_tokens,
      stop: model.stop,
      params: {
        timeout_ms: TIMEOUT_MS,
        temperature: Math.min(1.25, model.temperature + 0.08 * (attempt - 1)),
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
  if (options.write) {
    const allowed = clientAssetWrite(options.destPath, root)
    if (!allowed.ok) return { ok: false, error: allowed.error, rows: [], failed: [] }
  }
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
  const dest = options.destPath || captionManifestPath(root)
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
  if (options.write) publishCaptionPlan({ destPath: dest, plan })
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
      const allowed = clientAssetWrite(io.destPath, root)
      if (!allowed.ok) {
        console.error("FAIL generate-escape-captions: " + allowed.error)
        process.exit(1)
      }
      publishCaptionPlan({ destPath: io.destPath, plan: last.plan })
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
