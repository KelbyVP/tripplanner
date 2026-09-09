/**
 * sdxl-comfyui provider. The polling policy and the parameter readback
 * live here. Graph slots, history parsing, and image headers come from the
 * shared comfy-client library. Network wrappers live in comfy-http.mjs and
 * are untested by the gate.
 */
import fs from "node:fs"
import path from "node:path"
import { fileURLToPath } from "node:url"
import { postPrompt, pollHistory, fetchView } from "./comfy-http.mjs"
import comfy from "../../../kit/vendor/comfy-client.cjs"

const __dirname = path.dirname(fileURLToPath(import.meta.url))

export const PROVIDER_ID = "sdxl-comfyui"
export const MODEL_ID = "sdxl-illustration-checkpoint + style LoRA"

/**
 * Graph slots, history parsing, and image-header reading are shared with the
 * KVP Health Tracker. They live in kit/vendor/comfy-client.cjs, a vendored
 * copy of kvp-shared/ai/js/comfy-client/comfy-client.js. Re-export them so this
 * module keeps the surface its callers and tests already use.
 */
export const buildGraph = comfy.buildGraph
export const parseHistory = comfy.parseHistory
export const readImageSize = comfy.readImageSize

export function loadTemplate(templatePath) {
  const p =
    templatePath ||
    path.join(__dirname, "graphs", "sdxl-postcard.json")
  return JSON.parse(fs.readFileSync(p, "utf8"))
}

function graphParams(graph, fallback) {
  const nodes = Object.values(graph || {})
  const sampler = nodes.find((n) => n.class_type === "KSampler")
  const latent = nodes.find((n) => n.class_type === "EmptyLatentImage")
  const lora = nodes.find((n) => n.class_type === "LoraLoader")
  const inputs = (sampler && sampler.inputs) || {}
  const size = (latent && latent.inputs) || {}
  return {
    seed: inputs.seed != null ? inputs.seed : fallback.seed,
    steps: inputs.steps,
    cfg: inputs.cfg,
    sampler: inputs.sampler_name,
    width: size.width != null ? size.width : fallback.width,
    height: size.height != null ? size.height : fallback.height,
    lora: lora && lora.inputs ? lora.inputs.lora_name : undefined,
  }
}

export function nextPoll(state) {
  const now = state.now
  const started = state.started
  const timeoutMs = state.timeoutMs == null ? 600000 : state.timeoutMs
  const intervalMs = state.intervalMs == null ? 2000 : state.intervalMs
  if (now - started >= timeoutMs) {
    return { action: "timeout", error: "provider timed out" }
  }
  return { action: "wait", delayMs: intervalMs }
}

export async function generate(
  { prompt, negative, seed, width, height, params },
  io
) {
  const net = io || { postPrompt, pollHistory, fetchView }
  const now = io && io.now ? io.now : Date.now
  const sleep = io && io.sleep ? io.sleep : (ms) => new Promise((r) => setTimeout(r, ms))
  const base = (params && params.baseUrl) || process.env.TP_COMFY_URL
  if (!base) {
    throw new Error("TP_COMFY_URL is not set")
  }
  const template = loadTemplate(params && params.templatePath)
  const graph = buildGraph(template, {
    prompt,
    negative,
    seed,
    width,
    height,
    lora: params && params.lora,
    steps: params && params.steps,
    cfg: params && params.cfg,
    sampler: params && params.sampler,
  })
  const posted = await net.postPrompt(base, graph, params && params.clientId)
  const promptId = comfy.promptIdFrom(posted)
  if (!promptId) throw new Error("comfy did not return prompt_id")
  const started = now()
  const timeoutMs = (params && params.timeoutMs) || 600000
  while (true) {
    const decision = nextPoll({
      now: now(),
      started,
      timeoutMs,
      intervalMs: (params && params.intervalMs) || 2000,
    })
    if (decision.action === "timeout") throw new Error(decision.error)
    const hist = await net.pollHistory(base, promptId)
    const parsed = parseHistory(hist, promptId)
    if (parsed && parsed.error) throw new Error(parsed.error)
    if (parsed && parsed.filename) {
      const bytes = await net.fetchView(
        base,
        parsed.filename,
        parsed.subfolder,
        parsed.type
      )
      const used = graphParams(graph, { seed, width, height })
      const fromBytes = readImageSize(bytes)
      if (!fromBytes) {
        throw new Error("image headers missing width or height")
      }
      return {
        bytes,
        model_id: MODEL_ID,
        width: fromBytes.width,
        height: fromBytes.height,
        params: {
          seed: used.seed,
          steps: used.steps,
          cfg: used.cfg,
          sampler: used.sampler,
          width: fromBytes.width,
          height: fromBytes.height,
          lora: used.lora,
        },
      }
    }
    await sleep(decision.delayMs)
  }
}
