/**
 * ComfyUI network wrappers (Brief 08 §10.3).
 *
 * Every decision (URL shape, status reading, history parse) now lives in the
 * shared comfy-client library at kit/vendor/comfy-client.cjs. This file
 * holds one thing the library refuses to hold: the Node fetch transport.
 *
 * The exported signatures are unchanged, because sdxl-comfyui.mjs injects
 * this object as `io` and its tests substitute a fake with the same shape.
 *
 * This file is named in
 * --test-coverage-exclude=host/tools/artwork-providers/comfy-http.mjs
 * because a gate run cannot reach a ComfyUI instance. Item 3.5 of
 * the build brief is its proof.
 */
import comfy from "../../../kit/vendor/comfy-client.cjs"

/** The transport seam: request in, fetch Response out. */
export const nodeFetchTransport = {
  send(request) {
    return fetch(request.url, {
      method: request.method,
      headers: request.headers,
      body: request.body,
    })
  },
}

export async function postPrompt(baseUrl, graph, clientId) {
  return comfy.postPrompt(nodeFetchTransport, String(baseUrl), graph, clientId)
}

export async function pollHistory(baseUrl, promptId) {
  return comfy.pollHistory(nodeFetchTransport, String(baseUrl), promptId)
}

export async function fetchView(baseUrl, filename, subfolder, type) {
  return comfy.fetchView(nodeFetchTransport, String(baseUrl), {
    filename,
    subfolder,
    type,
  })
}
