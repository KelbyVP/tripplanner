/**
 * Deterministic fake caption provider for worker tests (Brief 09).
 * generate() matches the ollama-local signature: text, not image bytes.
 */
export const PROVIDER_ID = "fake"

export async function generate(input) {
  const opts = input || {}
  const params = opts.params || {}
  if (params.throw) {
    throw new Error(String(params.throw))
  }
  if (params.timeout) {
    throw new Error("provider timed out")
  }
  if (params.empty) {
    return { text: "", model_id: PROVIDER_ID, params: { seed: opts.seed } }
  }
  if (Array.isArray(params.script)) {
    const i = Number(params.scriptIndex) || 0
    const text = params.script[i] == null ? "" : String(params.script[i])
    return {
      text,
      model_id: PROVIDER_ID,
      params: { seed: opts.seed, scriptIndex: i },
    }
  }
  const text =
    params.text != null && params.text !== ""
      ? String(params.text)
      : "We sat on the rail."
  return {
    text,
    model_id: PROVIDER_ID,
    params: {
      prompt: opts.prompt,
      seed: opts.seed,
      max_tokens: opts.max_tokens,
      stop: opts.stop,
    },
  }
}
