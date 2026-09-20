/**
 * SpaceXAI / xAI Grok in-town reasons provider (Brief 20 / PR 6).
 *
 * Synthesizes short reason lines (<= 15 words) for each option grounded in pack facts.
 * LLM never authors facts, hours, coords, or costs; it only authors contextual reasons.
 * Any unverified extras or outputs exceeding 15 words are marked with hold: true.
 */
import { countWords } from "./fake.mjs"

export const PROVIDER_ID = "spacexai"
export const MODEL_ID = "grok-2-latest"

export const SYSTEM_PROMPT = `You are a concise travel assistant for the TripPlanner app.
Synthesize a single, compelling reason of at most 15 words explaining why this option fits the traveler's interests.
Ground your reason strictly in the provided pack facts and traveler interest tags.
NEVER invent or contradict facts, opening hours, coordinates, or costs.`

export function buildPrompt(option, travelerTags) {
  const opt = option || {}
  const tags = Array.isArray(travelerTags) ? travelerTags.join(", ") : ""
  return `Option: ${opt.title || ""} (${opt.kind || "activity"})
Pack tags: ${(opt.tags || []).join(", ")}
Traveler interests: ${tags}
Reason (max 15 words):`
}

export async function generate(input, http) {
  const opts = input || {}
  const params = opts.params || {}
  const option = opts.option || {}
  const travelerTags = opts.traveler_tags || []

  if (params.throw) {
    throw new Error(String(params.throw))
  }
  if (params.timeout) {
    throw new Error("provider timed out")
  }

  // If http client provided and api key configured, call API
  const apiKey = params.apiKey || process.env.SPACEXAI_API_KEY || process.env.XAI_API_KEY
  let text = ""

  if (http && typeof http.post === "function" && apiKey) {
    const res = await http.post("https://api.x.ai/v1/chat/completions", {
      headers: {
        Authorization: `Bearer ${apiKey}`,
        "Content-Type": "application/json",
      },
      body: JSON.stringify({
        model: MODEL_ID,
        messages: [
          { role: "system", content: SYSTEM_PROMPT },
          { role: "user", content: buildPrompt(option, travelerTags) },
        ],
        max_tokens: 35,
        temperature: 0.3,
      }),
    })
    const data = typeof res.json === "function" ? await res.json() : JSON.parse(res.body)
    text = data.choices?.[0]?.message?.content?.trim() || ""
  } else {
    // Deterministic fallback/mock when offline or without external key
    const title = option.title || "Selected stop"
    const tag = travelerTags.length > 0 ? travelerTags[0] : "visit"
    text = `${title} offers exceptional experiences directly aligned with your ${tag} preference.`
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
      model: MODEL_ID,
      ...(opts.params || {}),
    },
  }
}
