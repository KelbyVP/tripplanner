/**
 * Bounded 4-step text-compute fallback helper and CLI:
 *   1. Local Ollama (`TP_OLLAMA_URL`)
 *   2. PocketBase deterministic pack/facts endpoint (`/api/tp/ask` or `/api/tp/journal/draft`)
 *   3. Gemini API (`generativelanguage.googleapis.com`) using `TP_GEMINI_API_KEY` or
 *      `pb-gemini.secrets.json`, strictly gated by `evaluateGeminiBudget` with
 *      `allowPaidOverage` hard-locked to `false` and persistent monthly ledger JSON
 *      (zero retry on HTTP 429 or budget cap)
 *   4. Local deterministic cached facts (`answerPortQuestionOffline` / `draftJournalOffline`)
 */
import { existsSync, mkdirSync, readFileSync, writeFileSync } from "node:fs"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { runCli } from "./artwork-cli-bootstrap.mjs"
import { isHealthTrackerUrl } from "./lib/pb-connect.mjs"
import { repoRoot } from "./lib/repo-root.mjs"

const require = createRequire(import.meta.url)
const root = repoRoot()
const askLib = require(join(root, "host/pb_hooks/routes/ask_lib.js"))

export const DEFAULT_GEMINI_MODEL = "gemini-2.5-flash"

export function readGeminiApiKey(env = process.env, secretsPath = "") {
  const fromEnv = String(env.TP_GEMINI_API_KEY ?? "").trim()
  if (fromEnv) return fromEnv
  const file =
    secretsPath ||
    String(env.TP_GEMINI_SECRETS_PATH ?? "").trim() ||
    join(root, "host", "tools", "pb-gemini.secrets.json")
  if (!existsSync(file)) return ""
  try {
    const raw = JSON.parse(readFileSync(file, "utf8"))
    return String(raw.api_key ?? "").trim()
  } catch {
    return ""
  }
}

export function readLedger(ledgerPath) {
  if (!existsSync(ledgerPath)) return null
  try {
    return JSON.parse(readFileSync(ledgerPath, "utf8"))
  } catch {
    return null
  }
}

function saveLedger(ledgerPath, ledger) {
  mkdirSync(dirname(ledgerPath), { recursive: true })
  writeFileSync(ledgerPath, JSON.stringify(ledger, null, 2) + "\n", "utf8")
}

function buildPublicPrompt(mode, clean) {
  const summary = JSON.stringify(clean)
  if (mode === "journal") {
    return (
      "Write a short, factual travel journal paragraph in Simplified Technical English " +
      "using only this public itinerary context: " +
      summary
    )
  }
  return (
    "Answer this travel question concisely in Simplified Technical English " +
    "using only this public itinerary context: " +
    summary
  )
}

function formatResult(mode, text, source, step, extra = {}) {
  return { mode, text, answer: text, draft: text, source, step, ...extra }
}

async function tryOllamaStep(prompt, opts, env, fetchFn) {
  const base = String(opts.ollamaUrl || env.TP_OLLAMA_URL || "").trim().replace(/\/+$/, "")
  if (!base) return null
  try {
    const model = String(opts.ollamaModel || env.TP_OLLAMA_MODEL || "llama3.2").trim()
    const res = await fetchFn(base + "/api/generate", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ model, prompt, stream: false }),
    })
    if (!res.ok) return null
    const data = await res.json()
    const text = String(data.response ?? "").trim()
    return text ? text : null
  } catch {
    return null
  }
}

async function tryServerPackStep(mode, clean, opts, env, fetchFn) {
  const base = String(opts.serverUrl || env.TP_URL || "").trim().replace(/\/+$/, "")
  const auth = String(opts.authToken || env.TP_AUTH_TOKEN || "").trim()
  if (!base || !auth || isHealthTrackerUrl(base)) return null
  const endpoint = mode === "journal" ? "/api/tp/journal/draft" : "/api/tp/ask"
  const headers = { "Content-Type": "application/json", Authorization: auth }
  if (opts.deviceId) headers["X-TP-Device"] = String(opts.deviceId)
  try {
    const res = await fetchFn(base + endpoint, {
      method: "POST",
      headers,
      body: JSON.stringify(clean),
    })
    if (!res.ok) return null
    const data = await res.json()
    const text = String((mode === "journal" ? data.draft : data.answer) ?? "").trim()
    return text ? text : null
  } catch {
    return null
  }
}

async function tryGeminiStep(prompt, opts, env, fetchFn) {
  const key = String(opts.geminiApiKey || readGeminiApiKey(env, opts.secretsPath)).trim()
  if (!key) return null

  const ledgerPath =
    opts.ledgerPath ||
    env.TP_GEMINI_LEDGER_PATH ||
    join(root, "_work", "gemini-budget-ledger.json")
  const currentLedger = readLedger(ledgerPath)
  const budget = askLib.evaluateGeminiBudget(currentLedger, {
    now: opts.now,
    monthlyRequestCap: opts.monthlyRequestCap,
    monthlyTokenCap: opts.monthlyTokenCap,
    estimatedTokens: opts.estimatedTokens,
    allowPaidOverage: opts.allowPaidOverage === true,
  })
  if (!budget.ok) return null

  const model = String(opts.geminiModel || DEFAULT_GEMINI_MODEL).trim()
  const url = `https://generativelanguage.googleapis.com/v1beta/models/${model}:generateContent`
  try {
    const res = await fetchFn(url, {
      method: "POST",
      headers: {
        "Content-Type": "application/json",
        "x-goog-api-key": key,
      },
      body: JSON.stringify({
        contents: [{ role: "user", parts: [{ text: prompt }] }],
      }),
    })
    if (res.status === 429) {
      saveLedger(
        ledgerPath,
        askLib.recordGeminiUsage(currentLedger, { now: opts.now, tokens: 0, status: 429 })
      )
      return null
    }
    if (!res.ok) return null
    const data = await res.json()
    const parts = (data.candidates && data.candidates[0]?.content?.parts) || []
    const text = parts.map((p) => String(p.text ?? "")).join(" ").trim()
    if (!text) return null
    const usedTokens = Number(data.usageMetadata?.totalTokenCount) || 250
    const nextLedger = askLib.recordGeminiUsage(currentLedger, {
      now: opts.now,
      tokens: usedTokens,
      status: 200,
    })
    saveLedger(ledgerPath, nextLedger)
    return { text, budget: nextLedger }
  } catch {
    return null
  }
}

export async function runTextFallback(input, opts = {}) {
  const forbidden = askLib.findForbiddenFields(input)
  if (forbidden.length > 0) {
    throw new Error("text-fallback: forbidden private or media fields: " + forbidden.join(", "))
  }
  const env = opts.env || process.env
  const fetchFn = opts.fetchImpl || globalThis.fetch
  const mode = opts.mode === "journal" ? "journal" : "ask"
  const clean = askLib.sanitizePublicContext(input)
  const prompt = buildPublicPrompt(mode, clean)

  const step1 = await tryOllamaStep(prompt, opts, env, fetchFn)
  if (step1) return formatResult(mode, step1, "ollama_local", 1)

  const step2 = await tryServerPackStep(mode, clean, opts, env, fetchFn)
  if (step2) return formatResult(mode, step2, "server_pack_facts", 2)

  const step3 = await tryGeminiStep(prompt, opts, env, fetchFn)
  if (step3) {
    return formatResult(mode, step3.text, "gemini_subscription_quota", 3, {
      budget: step3.budget,
    })
  }

  const offline =
    mode === "journal"
      ? askLib.draftJournalOffline(clean, opts.facts || [])
      : askLib.answerPortQuestionOffline(clean, opts.facts || [])
  return formatResult(mode, offline, "cached_facts", 4)
}

export function parseCliArgs(argv = []) {
  let mode = "ask"
  const context = {}
  const map = {
    "--place": "place_name",
    "--country": "country",
    "--date": "date",
    "--kind": "kind",
    "--question": "question",
  }
  for (let i = 0; i < argv.length; i++) {
    const flag = argv[i]
    const next = argv[i + 1]
    if (flag === "--mode" && next) {
      mode = next === "journal" ? "journal" : "ask"
      i++
    } else if (map[flag] && next) {
      context[map[flag]] = next
      i++
    }
  }
  return { mode, context }
}

export async function runTextFallbackCli(argv = process.argv.slice(2), seams = {}) {
  const parsed = parseCliArgs(argv)
  const out = await runTextFallback(parsed.context, {
    mode: parsed.mode,
    env: seams.env ?? process.env,
    fetchImpl: seams.fetchImpl,
  })
  const output = seams.output || ((s) => process.stdout.write(s))
  output(JSON.stringify(out) + "\n")
  return 0
}

runCli(import.meta.url, runTextFallbackCli)
