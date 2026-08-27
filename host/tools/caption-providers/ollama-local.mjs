/**
 * ollama-local writer (Brief 09).
 *
 * An ADAPTER over host/tools/provider-ollama.mjs, not a second implementation. What
 * is caption's is the four values in CAPTION_DEFAULTS and the fact that a
 * caption answer IS the text: no JSON to read, no minutes to check. Everything
 * about speaking to the daemon - body shape, empty-answer classification, the
 * timeout rule, the base-url ladder - is shared with the walk provider, which
 * asks the same daemon the same way.
 */
import {
  DEFAULT_TIMEOUT_MS,
  askOllama,
  buildGenerateBody as buildBody,
  classifyGenerateResult,
  nextProviderRetry,
  timeoutMsOf as sharedTimeoutMsOf,
} from "../provider-ollama.mjs"

export const PROVIDER_ID = "ollama-local"
export const MODEL_ID = "llama3.2:3b"
export { DEFAULT_TIMEOUT_MS, classifyGenerateResult, nextProviderRetry }

/**
 * Caption's data, not caption's code. A caption is four to six words, so 24
 * predicted tokens and a newline stop are the whole shape; the answer is free
 * text, so no `format` is asked for.
 */
export const CAPTION_DEFAULTS = {
  model: MODEL_ID,
  temperature: 0.7,
  num_predict: 24,
  stop: ["\n"],
}

export function buildGenerateBody(input) {
  return buildBody(input, CAPTION_DEFAULTS)
}

export function timeoutMsOf(params) {
  return sharedTimeoutMsOf(params, DEFAULT_TIMEOUT_MS)
}

export async function generate(input, http) {
  return askOllama(input, http, CAPTION_DEFAULTS)
}
