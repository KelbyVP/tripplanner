/**
 * The one place a local-model call touches the network.
 *
 * This file holds a fetch and a return. Every decision - body shape, timeout
 * classification, what counts as an empty answer - lives in provider-ollama.mjs,
 * which has no fetch and is measured like any other production file.
 *
 * It used to sit at host/tools/caption-providers/ollama-http.mjs. The wrapper was
 * never caption's: it is Ollama's, and the walk provider needs the same one.
 * Leaving it under caption-providers/ would have meant either a second copy or
 * a walk provider reaching into the caption directory, and the first of those
 * is the shape that let `captions` miss the autodate fields `artworks` got.
 *
 * Named in --test-coverage-exclude=host/tools/provider-ollama-http.mjs (tools/verify.ps1).
 */
export async function postGenerate(baseUrl, body, timeoutMs) {
  const ms = timeoutMs == null ? 15000 : Number(timeoutMs)
  const ctrl = new AbortController()
  const timer = setTimeout(() => ctrl.abort(), ms)
  try {
    const res = await fetch(String(baseUrl) + "/api/generate", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify(body),
      signal: ctrl.signal,
    })
    if (!res || !res.ok) {
      const status = res && res.status
      const err = new Error("postGenerate failed " + status)
      err.status = status
      throw err
    }
    return res.json()
  } catch (err) {
    if (err && (err.name === "AbortError" || err.name === "TimeoutError")) {
      throw new Error("provider timed out")
    }
    throw err
  } finally {
    clearTimeout(timer)
  }
}
