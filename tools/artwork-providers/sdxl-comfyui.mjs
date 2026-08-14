/**
 * sdxl-comfyui provider. Pure graph build and history parse live here.
 * Network wrappers live in comfy-http.mjs and are untested by the gate.
 */
import fs from "node:fs"
import path from "node:path"
import { fileURLToPath } from "node:url"
import { postPrompt, pollHistory, fetchView } from "./comfy-http.mjs"

const __dirname = path.dirname(fileURLToPath(import.meta.url))

export const PROVIDER_ID = "sdxl-comfyui"
export const MODEL_ID = "sdxl-illustration-checkpoint + style LoRA"

function findNode(graph, pred, slotName) {
  for (const id of Object.keys(graph)) {
    const node = graph[id]
    if (pred(node)) return { id, node }
  }
  throw new Error("missing graph slot: " + slotName)
}

export function loadTemplate(templatePath) {
  const p =
    templatePath ||
    path.join(__dirname, "graphs", "sdxl-postcard.json")
  return JSON.parse(fs.readFileSync(p, "utf8"))
}

export function buildGraph(template, values) {
  if (!template || typeof template !== "object") {
    throw new Error("missing graph slot: template")
  }
  const graph = JSON.parse(JSON.stringify(template))
  const set = (slotName, pred, field, value) => {
    const found = findNode(graph, pred, slotName)
    found.node.inputs = found.node.inputs || {}
    found.node.inputs[field] = value
  }
  set(
    "positive",
    (n) => n._meta && n._meta.title === "positive",
    "text",
    values.prompt
  )
  set(
    "negative",
    (n) => n._meta && n._meta.title === "negative",
    "text",
    values.negative
  )
  set("seed", (n) => n.class_type === "KSampler", "seed", values.seed)
  if (values.steps != null) {
    set("steps", (n) => n.class_type === "KSampler", "steps", values.steps)
  }
  if (values.cfg != null) {
    set("cfg", (n) => n.class_type === "KSampler", "cfg", values.cfg)
  }
  if (values.sampler) {
    set(
      "sampler",
      (n) => n.class_type === "KSampler",
      "sampler_name",
      values.sampler
    )
  }
  set(
    "width",
    (n) => n.class_type === "EmptyLatentImage",
    "width",
    values.width
  )
  set(
    "height",
    (n) => n.class_type === "EmptyLatentImage",
    "height",
    values.height
  )
  if (values.lora) {
    set("lora", (n) => n.class_type === "LoraLoader", "lora_name", values.lora)
  }
  return graph
}

export function parseHistory(historyJson, promptId) {
  if (!historyJson || typeof historyJson !== "object") return null
  const rec = promptId ? historyJson[promptId] : historyJson
  const body = rec || historyJson
  if (body.status && body.status.status_str === "error") {
    return { error: String(body.status.messages || "comfy error") }
  }
  const outputs = body.outputs
  if (!outputs) return null
  for (const id of Object.keys(outputs)) {
    const images = outputs[id] && outputs[id].images
    if (Array.isArray(images) && images[0]) {
      return {
        filename: images[0].filename,
        subfolder: images[0].subfolder || "",
        type: images[0].type || "output",
      }
    }
  }
  if (body.error) return { error: String(body.error) }
  return null
}

export function readImageSize(bytes) {
  const buf = bytes instanceof Uint8Array ? bytes : new Uint8Array(bytes || [])
  if (
    buf.length >= 24 &&
    buf[0] === 137 &&
    buf[1] === 80 &&
    buf[2] === 78 &&
    buf[3] === 71
  ) {
    const view = new DataView(buf.buffer, buf.byteOffset, buf.byteLength)
    return { width: view.getUint32(16), height: view.getUint32(20) }
  }
  if (buf.length > 4 && buf[0] === 0xff && buf[1] === 0xd8) {
    let i = 2
    while (i + 9 < buf.length) {
      if (buf[i] !== 0xff) break
      const marker = buf[i + 1]
      const size = (buf[i + 2] << 8) | buf[i + 3]
      if (marker === 0xc0 || marker === 0xc1 || marker === 0xc2) {
        return {
          height: (buf[i + 5] << 8) | buf[i + 6],
          width: (buf[i + 7] << 8) | buf[i + 8],
        }
      }
      i += 2 + size
    }
  }
  if (
    buf.length >= 16 &&
    buf[0] === 0x52 &&
    buf[1] === 0x49 &&
    buf[2] === 0x46 &&
    buf[3] === 0x46 &&
    buf[8] === 0x57 &&
    buf[9] === 0x45 &&
    buf[10] === 0x42 &&
    buf[11] === 0x50
  ) {
    const tag = String.fromCharCode(buf[12], buf[13], buf[14], buf[15])
    if (tag === "VP8X" && buf.length >= 30) {
      return {
        width: 1 + (buf[24] | (buf[25] << 8) | (buf[26] << 16)),
        height: 1 + (buf[27] | (buf[28] << 8) | (buf[29] << 16)),
      }
    }
    if (tag === "VP8 " && buf[20] === 0x9d && buf[21] === 0x01 && buf[22] === 0x2a) {
      return {
        width: buf[23] | ((buf[24] & 0x3f) << 8),
        height: buf[25] | ((buf[26] & 0x3f) << 8),
      }
    }
    if (tag === "VP8L" && buf.length >= 25) {
      const bits = buf[21] | (buf[22] << 8) | (buf[23] << 16) | (buf[24] << 24)
      return { width: (bits & 0x3fff) + 1, height: ((bits >> 14) & 0x3fff) + 1 }
    }
  }
  return null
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
  const promptId = posted && posted.prompt_id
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
