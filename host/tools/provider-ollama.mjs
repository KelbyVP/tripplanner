/**
 * One HTTP-and-parse core for every local-model provider (invariant I3).
 *
 * WHY THIS EXISTS
 * ---------------
 * `host/tools/caption-providers/ollama-local.mjs` was the shipped, working pattern
 * for talking to the Ollama daemon on this machine: POST /api/generate, no API
 * key, no cloud call. The walk provider asks the same daemon the same way. Held
 * twice, the two would have shared roughly sixty identical lines - the body
 * builder, the empty-answer classifier, the timeout rule, the base-url ladder -
 * and a fix to one would have been invisible in the other. That is the shape
 * CLAUDE.md names outright: do not add a third copy, and do not add a second.
 *
 * WHAT IS SHARED, AND WHAT IS NOT
 * -------------------------------
 * Shared: everything about SPEAKING to Ollama. The caller hands in a `defaults`
 * bag - model, temperature, num_predict, stop, format - so the two providers
 * differ in data, not in code.
 *
 * Not shared, because the asset physics genuinely differ: what the reply MEANS.
 * A caption answer is the text itself, trimmed. A walk answer is a JSON object
 * carrying two whole minute counts and a basis sentence, and reading it is
 * walk-providers/ollama-local.mjs's own job.
 *
 * No fetch lives here. host/tools/provider-ollama-http.mjs holds that, and only
 * that, so this file is measured like any other production file.
 */
import { postGenerate } from "./provider-ollama-http.mjs"

export const DEFAULT_TIMEOUT_MS = 15000
export const DEFAULT_BASE_URL = "http://127.0.0.1:11434"

/**
 * The /api/generate body.
 *
 * `stop` sits on the body, not inside `options` - that is where Ollama reads
 * it. A caller's own `stop` wins only when it is an array: a scalar is not a
 * stop list, and silently wrapping one would make a typo look deliberate.
 * `format` is set only when the defaults ask for it, so a provider that wants
 * free text does not get a JSON-constrained decoder it never asked for.
 */
export function buildGenerateBody(input, defaults) {
  const d = defaults || {}
  const opts = input || {}
  const body = {
    model: opts.model || d.model || "",
    prompt: String(opts.prompt || ""),
    stream: false,
    stop: Array.isArray(opts.stop) ? opts.stop : d.stop || [],
    options: {
      seed: opts.seed == null || opts.seed === "" ? 0 : Number(opts.seed),
      temperature:
        opts.temperature == null ? Number(d.temperature || 0) : Number(opts.temperature),
      num_predict:
        opts.max_tokens == null ? Number(d.num_predict || 0) : Number(opts.max_tokens),
    },
  }
  if (d.format) body.format = d.format
  return body
}

/**
 * Did the daemon say anything?
 *
 * An error field, a missing body and whitespace are the same outcome from the
 * caller's side - there is no answer - but they are named separately so the
 * worker can record which one happened on the row.
 */
export function classifyGenerateResult(payload) {
  if (!payload || typeof payload !== "object") {
    return { ok: false, error: "empty body" }
  }
  if (payload.error) {
    return { ok: false, error: String(payload.error) }
  }
  const raw =
    payload.response != null
      ? payload.response
      : payload.text != null
        ? payload.text
        : ""
  const text = String(raw).trim()
  if (!text) return { ok: false, error: "empty body" }
  return { ok: true, text }
}

export function nextProviderRetry(fails) {
  return Number(fails) < 3
}

export function timeoutMsOf(params, fallback) {
  const floor = fallback == null ? DEFAULT_TIMEOUT_MS : Number(fallback)
  const n = params && params.timeout_ms
  if (n == null || n === "") return floor
  const v = Number(n)
  return Number.isFinite(v) && v > 0 ? v : floor
}

/**
 * Explicit params, then the environment, then the loopback daemon. There is no
 * cloud endpoint in this ladder and no API key anywhere in it.
 */
export function baseUrlOf(params) {
  const p = params || {}
  return p.base_url || process.env.TP_OLLAMA_URL || DEFAULT_BASE_URL
}

/**
 * Ask the model once and return its raw text with the provenance around it.
 *
 * `http` is the seam: every test injects a function here, so no test in this
 * repo opens a socket. `model_id` prefers what the daemon reports it actually
 * ran, and falls back to the model that was asked for - never to a constant,
 * because a later reader has to be able to tell which model produced a number.
 */
export async function askOllama(input, http, defaults) {
  const opts = input || {}
  const params = opts.params || {}
  const d = defaults || {}
  const timeout = timeoutMsOf(params, d.timeout_ms)
  const body = buildGenerateBody(
    {
      prompt: opts.prompt,
      seed: opts.seed,
      max_tokens: opts.max_tokens,
      stop: opts.stop,
      model: params.model,
      temperature: params.temperature,
    },
    d
  )
  const post = typeof http === "function" ? http : postGenerate
  const payload = await post(baseUrlOf(params), body, timeout)
  const check = classifyGenerateResult(payload)
  if (!check.ok) throw new Error(check.error)
  return {
    text: check.text,
    model_id: (payload && payload.model) || body.model,
    params: {
      seed: body.options.seed,
      temperature: body.options.temperature,
      num_predict: body.options.num_predict,
      timeout_ms: timeout,
      stop: body.stop,
    },
  }
}
