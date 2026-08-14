/**
 * Provider registry (Brief 08 K13).
 * An unknown id returns a named error and does not throw.
 */
import * as fake from "./fake.mjs"
import * as sdxl from "./sdxl-comfyui.mjs"

export function getProvider(id) {
  if (id === "fake") {
    return { ok: true, id, generate: fake.generate }
  }
  if (id === "sdxl-comfyui") {
    return { ok: true, id, generate: sdxl.generate }
  }
  if (id === "flux-comfyui") {
    return { ok: false, error: "provider not built", id }
  }
  return { ok: false, error: "unknown provider: " + String(id), id }
}

export function providerSignature(fn) {
  return typeof fn === "function" && fn.length >= 1
}
