/**
 * Deterministic fake in-town reason provider for pipeline tests (Brief 20 / PR 6).
 * Generates concise contextual reasons (<= 15 words) grounded in pack facts.
 */
export const PROVIDER_ID = "fake"

export function countWords(str) {
  if (!str) return 0
  const trimmed = str.trim()
  if (!trimmed) return 0
  return trimmed.split(/\s+/).length
}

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
    return {
      reason: "",
      word_count: 0,
      hold: false,
      model_id: PROVIDER_ID,
      params: { seed: opts.seed, ...(opts.params || {}) },
    }
  }

  const option = opts.option || {}
  const travelerTags = opts.traveler_tags || []

  let text = params.reason != null ? String(params.reason) : null
  if (!text) {
    const title = option.title || "Local site"
    const matchedTag = travelerTags.length > 0 ? travelerTags[0] : "curated"
    text = `Historic ${title} offering highlights perfectly matched to your ${matchedTag} interest.`
  }

  const wordCount = countWords(text)
  const isHold = Boolean(params.hold || params.unverified_extras || wordCount > 15)

  return {
    reason: text,
    word_count: wordCount,
    hold: isHold,
    model_id: PROVIDER_ID,
    params: {
      seed: opts.seed,
      ...(opts.params || {}),
    },
  }
}
