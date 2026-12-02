/**
 * SpaceXAI / xAI Grok in-town reasons provider (Brief 20 / PR 6).
 *
 * Synthesizes short reason lines (<= 15 words) for each option grounded in pack facts.
 * LLM never authors facts, hours, coords, or costs; it only authors contextual reasons.
 * Any unverified extras or outputs exceeding 15 words are marked with hold: true.
 */
import { countWords } from "./words.mjs"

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

async function defaultPost(url, opts) {
  const res = await fetch(url, { method: "POST", headers: opts.headers, body: opts.body })
  return { status: res.status, body: await res.text() }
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

  const apiKey = params.apiKey || process.env.SPACEXAI_API_KEY || process.env.XAI_API_KEY
  if (!apiKey)
    throw new Error("spacexai api key is missing")

  const client = http && typeof http.post === "function" ? http : { post: defaultPost }
  const res = await client.post("https://api.x.ai/v1/chat/completions", {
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
  const status = typeof res.status === "number" ? res.status : 200
  if (status < 200 || status >= 300)
    throw new Error(`spacexai http ${status}`)
  const data = typeof res.json === "function" ? await res.json() : JSON.parse(res.body)
  const text = data.choices?.[0]?.message?.content?.trim() || ""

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
