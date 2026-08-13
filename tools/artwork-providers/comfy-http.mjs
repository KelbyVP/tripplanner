/**
 * ComfyUI network wrappers (Brief 08 §10.3).
 *
 * These three functions hold a fetch and a return. Every decision
 * (retry, timeout, status reading, error text) lives in buildGraph,
 * parseHistory, or nextPoll. This file is named in
 * --test-coverage-exclude=tools/artwork-providers/comfy-http.mjs
 * because a gate run cannot reach a ComfyUI instance. Item 3.5 of
 * the build brief is their proof.
 */
async function requireOk(res, label) {
  if (res && res.ok) return res
  const status = res && res.status
  const err = new Error(label + " failed " + status)
  err.name = "ComfyHttpError"
  err.status = status
  throw err
}

export async function postPrompt(baseUrl, graph, clientId) {
  const res = await fetch(String(baseUrl) + "/prompt", {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ prompt: graph, client_id: clientId }),
  })
  await requireOk(res, "postPrompt")
  return res.json()
}

export async function pollHistory(baseUrl, promptId) {
  const res = await fetch(String(baseUrl) + "/history/" + promptId)
  await requireOk(res, "pollHistory")
  return res.json()
}

export async function fetchView(baseUrl, filename, subfolder, type) {
  const q =
    "filename=" +
    encodeURIComponent(filename) +
    "&subfolder=" +
    encodeURIComponent(subfolder || "") +
    "&type=" +
    encodeURIComponent(type || "output")
  const res = await fetch(String(baseUrl) + "/view?" + q)
  await requireOk(res, "fetchView")
  return new Uint8Array(await res.arrayBuffer())
}
