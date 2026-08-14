/**
 * Caption provider registry (Brief 09).
 * An unknown id returns a named error and does not throw.
 */
import * as fake from "./fake.mjs"
import * as ollama from "./ollama-local.mjs"

export function getProvider(id) {
  if (id === "fake") {
    return { ok: true, id, generate: fake.generate }
  }
  if (id === "ollama-local") {
    return { ok: true, id, generate: ollama.generate }
  }
  return { ok: false, error: "unknown provider: " + String(id), id }
}

export function providerSignature(fn) {
  return typeof fn === "function" && fn.length >= 1
}
