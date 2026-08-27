/**
 * The walk provider that actually answers: the local Ollama model.
 *
 * An ADAPTER over host/tools/provider-ollama.mjs, the same core the caption provider
 * sits on. No API key, no cloud call, no network in any test - the transport is
 * an argument.
 *
 * THE MODEL, AND WHY IT IS NOT THE CAPTION ONE
 * --------------------------------------------
 * Captions default to llama3.2:3b because a caption is a VOICE task: four to
 * six words in a register, where a small model is enough. Walk minutes are a
 * FACTUAL ESTIMATION task - how far the berth a large cruise ship is assigned
 * sits from the first street a visitor would call the centre - and a 3b model
 * is materially worse at it. Both models are on this machine, so the default
 * here is qwen3:14b. TP_OLLAMA_WALK_MODEL overrides it, and `params.model` on
 * the row beats both.
 *
 * `model_id` is recorded on every generated row (the worker writes
 * result.model_id) because a later reader has to be able to tell which model
 * produced a number. That is the whole reason these minutes stopped being
 * hand-estimated.
 *
 * WHAT THIS FILE OWNS
 * -------------------
 * Reading the reply. A caption answer is the text; a walk answer is an object
 * carrying two whole minute counts and one sentence naming the route. Nothing
 * here rounds, clamps or coerces: a model that answers "18" has not given a
 * number of minutes and a model that answers 18.4 has not given a whole one,
 * and the client refuses both outright (LeaveByWalkPack::duration answers -1
 * for absent, non-numeric, fractional and negative alike). Bounds are NOT
 * checked here - walk_lib.minutesPresent is the one gate for "usable minutes",
 * read at both ends of the pipeline.
 */
import { askOllama } from "../provider-ollama.mjs"

export const PROVIDER_ID = "ollama-local"

/** Estimation, not voice. See the header. */
export const DEFAULT_MODEL_ID = "qwen3:14b"

/** Enough tokens for a JSON object with one sentence in it, and no more. */
export const NUM_PREDICT = 512

/**
 * The shape this provider requires back, sent to Ollama as a structured-output
 * schema (`format`).
 *
 * Asking for `format: "json"` and nothing else is not enough, and that is not a
 * guess: qwen3:14b answered the curated question with a valid JSON object whose
 * keys were its own invention and none of them `walk_min`. The curated question
 * in walk_method_pack.js is deliberately about the PLACE and says nothing about
 * key names - a maps provider would need no schema at all - so the answer SHAPE
 * is this provider's contract with this daemon, and it belongs here.
 *
 * `integer`, not `number`: a fractional minute is rejected downstream by
 * parseAnswer and again by walk_lib.minutesPresent, and there is no reason to
 * let the model produce one in the first place.
 */
export const ANSWER_SCHEMA = {
  type: "object",
  properties: {
    walk_min: { type: "integer" },
    taxi_min: { type: "integer" },
    basis: { type: "string" },
  },
  required: ["walk_min", "taxi_min", "basis"],
}

export function modelIdOf(params) {
  const p = params || {}
  return p.model || process.env.TP_OLLAMA_WALK_MODEL || DEFAULT_MODEL_ID
}

/**
 * Walk's data, not walk's code.
 *
 * `format` is the ANSWER_SCHEMA above, not the string "json", because the
 * answer is a named shape rather than merely well-formed. No stop token,
 * because a JSON object spans lines and "\n" would truncate it mid-answer.
 * Temperature 0 because the same question at the same seed should give the same
 * estimate - a walk answer is right or wrong on its own, so variety is noise.
 */
export function walkDefaults(params) {
  return {
    model: modelIdOf(params),
    temperature: 0,
    num_predict: NUM_PREDICT,
    stop: [],
    format: ANSWER_SCHEMA,
  }
}

/** A thinking model's block is a formatting artefact, not part of the answer. */
export function stripThinking(text) {
  if (text == null) return ""
  return String(text).replace(/<think>[\s\S]*?<\/think>/gi, "")
}

/**
 * The first balanced `{...}` in the text, or "".
 *
 * Not a regex: an object with a nested object in it has to survive, and
 * `/\{.*\}/` would take the first closing brace. Braces inside strings are not
 * tracked, which is why an unbalanced answer returns "" and raises upstream
 * rather than being repaired here.
 */
export function extractJsonObject(text) {
  const s = text == null ? "" : String(text)
  const start = s.indexOf("{")
  if (start < 0) return ""
  let depth = 0
  for (let i = start; i < s.length; i += 1) {
    if (s[i] === "{") depth += 1
    else if (s[i] === "}") {
      depth -= 1
      if (depth === 0) return s.slice(start, i + 1)
    }
  }
  return ""
}

function wholeMinutes(value, name) {
  if (typeof value !== "number" || !Number.isFinite(value)) {
    throw new Error(name + " is not a number: " + JSON.stringify(value))
  }
  if (value % 1 !== 0) {
    throw new Error(name + " is not a whole number of minutes: " + value)
  }
  return value
}

/**
 * The model's reply as three fields, or a raise naming what was wrong.
 *
 * Every raise here becomes the walk row's `error` column through the worker's
 * failure path, so the wording is the record of which answer was rejected.
 */
export function parseAnswer(text) {
  const body = extractJsonObject(stripThinking(text))
  let parsed = null
  if (body) {
    try {
      parsed = JSON.parse(body)
    } catch (err) {
      parsed = null
    }
  }
  if (!parsed || typeof parsed !== "object" || Array.isArray(parsed)) {
    throw new Error("provider answer is not JSON")
  }
  const walk = wholeMinutes(parsed.walk_min, "walk_min")
  const taxi = wholeMinutes(parsed.taxi_min, "taxi_min")
  const basis = typeof parsed.basis === "string" ? parsed.basis.trim() : ""
  if (!basis) throw new Error("basis is missing from the provider answer")
  return { walk_min: walk, taxi_min: taxi, basis: basis }
}

export async function generate(input, http) {
  const opts = input || {}
  const answer = await askOllama(opts, http, walkDefaults(opts.params))
  const read = parseAnswer(answer.text)
  return {
    walk_min: read.walk_min,
    taxi_min: read.taxi_min,
    basis: read.basis,
    model_id: answer.model_id,
    params: answer.params,
  }
}
