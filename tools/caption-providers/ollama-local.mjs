/**
 * ollama-local writer (Brief 09). Pure body/classify/retry live here.
 * HTTP wrappers live in ollama-http.mjs.
 */
import { postGenerate } from "./ollama-http.mjs"

export const PROVIDER_ID = "ollama-local"
export const MODEL_ID = "llama3.2:3b"
export const DEFAULT_TIMEOUT_MS = 15000

export function buildGenerateBody(input) {
  const opts = input || {}
  return {
    model: opts.model || MODEL_ID,
    prompt: String(opts.prompt || ""),
    stream: false,
    stop: Array.isArray(opts.stop) ? opts.stop : ["\n"],
    options: {
      seed: opts.seed == null || opts.seed === "" ? 0 : Number(opts.seed),
      temperature: opts.temperature == null ? 0.7 : Number(opts.temperature),
      num_predict: opts.max_tokens == null ? 24 : Number(opts.max_tokens),
    },
  }
}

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

export function timeoutMsOf(params) {
  const n = params && params.timeout_ms
  if (n == null || n === "") return DEFAULT_TIMEOUT_MS
  const v = Number(n)
  return Number.isFinite(v) && v > 0 ? v : DEFAULT_TIMEOUT_MS
}

export async function generate(input, http) {
  const opts = input || {}
  const params = opts.params || {}
  const timeout = timeoutMsOf(params)
  const body = buildGenerateBody({
    prompt: opts.prompt,
    seed: opts.seed,
    max_tokens: opts.max_tokens,
    stop: opts.stop,
    model: params.model,
    temperature: params.temperature,
  })
  const base =
    params.base_url || process.env.TP_OLLAMA_URL || "http://127.0.0.1:11434"
  const post = typeof http === "function" ? http : postGenerate
  const payload = await post(base, body, timeout)
  const check = classifyGenerateResult(payload)
  if (!check.ok) {
    throw new Error(check.error)
  }
  return {
    text: check.text,
    model_id: (payload && payload.model) || MODEL_ID,
    params: {
      seed: body.options.seed,
      temperature: body.options.temperature,
      num_predict: body.options.num_predict,
      timeout_ms: timeout,
      stop: body.stop,
    },
  }
}
