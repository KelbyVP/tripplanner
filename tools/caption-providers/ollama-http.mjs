/**
 * Ollama network wrappers (Brief 09).
 *
 * These functions hold a fetch and a return. Decisions (body shape,
 * timeout classification, retry) live in ollama-local.mjs.
 * Named in --test-coverage-exclude=tools/caption-providers/ollama-http.mjs.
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
