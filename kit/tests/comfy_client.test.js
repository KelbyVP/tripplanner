/**
 * comfy-client shared library (TDD 01 §8 phase 5.1).
 *
 * The library is pure. Every call that touches the network goes through an
 * injected transport, so this suite drives postPrompt, pollHistory, and
 * fetchView through fakes. Two fake shapes appear on purpose:
 *
 *   - a Node shape: a Promise, res.status, res.json(), res.arrayBuffer()
 *   - a goja shape: a plain value, res.statusCode, res.json as a property
 *
 * The Health Tracker runs inside PocketBase's goja engine, so both shapes
 * must work. The suite covers expected, edge, and error cases for each.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import fs from "node:fs"
import path from "node:path"
import os from "node:os"
import { fileURLToPath } from "node:url"
import { createRequire } from "node:module"

import comfy from "../vendor/comfy-client.cjs"
import {
  defaultPaths,
  normalizeText,
  sourceHash,
  renderVendored,
  parseVendored,
  checkTarget,
  runSync,
  isMainModule,
} from "../../host/tools/sync-comfy-client.mjs"

const __dirname = path.dirname(fileURLToPath(import.meta.url))
const root = path.join(__dirname, "..", "..")

/** A transport that records the request and returns a Node-shaped response. */
function nodeTransport(response, sink) {
  return {
    send(request) {
      if (sink) sink.push(request)
      return Promise.resolve(response)
    },
  }
}

/** A transport that returns a goja-shaped response with no Promise at all. */
function gojaTransport(response, sink) {
  return function (request) {
    if (sink) sink.push(request)
    return response
  }
}

function jsonResponseNode(status, body) {
  return { status, ok: status >= 200 && status < 300, json: () => Promise.resolve(body) }
}

function jsonResponseGoja(statusCode, body) {
  return { statusCode, json: body }
}

function pngBytes(width, height) {
  const b = new Uint8Array(24)
  b[0] = 137
  b[1] = 80
  b[2] = 78
  b[3] = 71
  const view = new DataView(b.buffer)
  view.setUint32(16, width)
  view.setUint32(20, height)
  return b
}

describe("comfy-client: base URL and endpoint URLs", () => {
  it("normalizeBaseUrl trims and strips trailing slashes (expected)", () => {
    assert.equal(comfy.normalizeBaseUrl("http://host:8188"), "http://host:8188")
    assert.equal(comfy.normalizeBaseUrl("  http://host:8188/  "), "http://host:8188")
    assert.equal(comfy.normalizeBaseUrl("http://host:8188///"), "http://host:8188")
  })

  it("normalizeBaseUrl returns an empty string for absent values (edge)", () => {
    assert.equal(comfy.normalizeBaseUrl(null), "")
    assert.equal(comfy.normalizeBaseUrl(undefined), "")
    assert.equal(comfy.normalizeBaseUrl("   "), "")
    assert.equal(comfy.normalizeBaseUrl(1234), "1234")
  })

  it("builds the three endpoint URLs (expected)", () => {
    assert.equal(comfy.promptUrl("http://h"), "http://h/prompt")
    assert.equal(comfy.historyUrl("http://h", "p1"), "http://h/history/p1")
    assert.equal(
      comfy.viewUrl("http://h", { filename: "a b.png", subfolder: "s/x", type: "temp" }),
      "http://h/view?filename=a%20b.png&subfolder=s%2Fx&type=temp"
    )
  })

  it("viewUrl defaults subfolder and type (edge)", () => {
    assert.equal(
      comfy.viewUrl("http://h", { filename: "a.png" }),
      "http://h/view?filename=a.png&subfolder=&type=output"
    )
    assert.equal(
      comfy.viewUrl("http://h", null),
      "http://h/view?filename=&subfolder=&type=output"
    )
  })

  it("historyUrl encodes the prompt id (boundary)", () => {
    assert.equal(comfy.historyUrl("http://h", "a/b"), "http://h/history/a%2Fb")
  })
})

describe("comfy-client: request builders", () => {
  it("buildPromptRequest carries the graph and the client id (expected)", () => {
    const req = comfy.buildPromptRequest("http://h", { "1": {} }, "kvp-food-image")
    assert.equal(req.url, "http://h/prompt")
    assert.equal(req.method, "POST")
    assert.deepEqual(req.headers, { "Content-Type": "application/json" })
    assert.deepEqual(JSON.parse(req.body), {
      prompt: { "1": {} },
      client_id: "kvp-food-image",
    })
    assert.equal("timeout" in req, false)
  })

  it("buildPromptRequest keeps an explicit timeout (edge)", () => {
    const req = comfy.buildPromptRequest("http://h", {}, "c", { timeout: 10 })
    assert.equal(req.timeout, 10)
  })

  it("buildHistoryRequest and buildViewRequest are GETs (expected)", () => {
    const hist = comfy.buildHistoryRequest("http://h", "p1", { timeout: 8 })
    assert.deepEqual(hist, { url: "http://h/history/p1", method: "GET", timeout: 8 })
    const view = comfy.buildViewRequest("http://h", { filename: "a.png" })
    assert.equal(view.method, "GET")
    assert.equal(view.binary, true)
    assert.equal(view.url, "http://h/view?filename=a.png&subfolder=&type=output")
  })

  it("a non-numeric timeout is dropped (boundary)", () => {
    const req = comfy.buildHistoryRequest("http://h", "p1", { timeout: "8" })
    assert.equal("timeout" in req, false)
  })
})

describe("comfy-client: response readers", () => {
  it("reads status from status or statusCode (expected)", () => {
    assert.equal(comfy.responseStatus({ status: 200 }), 200)
    assert.equal(comfy.responseStatus({ statusCode: 502 }), 502)
    assert.equal(comfy.responseStatus(null), undefined)
    assert.equal(comfy.responseStatus({}), undefined)
  })

  it("responseOk honours an explicit ok flag then the status range (edge)", () => {
    assert.equal(comfy.responseOk({ ok: true }), true)
    assert.equal(comfy.responseOk({ ok: false, status: 200 }), false)
    assert.equal(comfy.responseOk({ statusCode: 299 }), true)
    assert.equal(comfy.responseOk({ statusCode: 300 }), false)
    assert.equal(comfy.responseOk({ statusCode: 199 }), false)
    assert.equal(comfy.responseOk(null), false)
    assert.equal(comfy.responseOk({}), false)
  })

  it("requireOk throws ComfyHttpError with the status (error)", () => {
    assert.equal(comfy.requireOk({ status: 200 }).status, 200)
    assert.throws(
      () => comfy.requireOk({ status: 500 }, "postPrompt"),
      (err) => {
        assert.equal(err.name, "ComfyHttpError")
        assert.equal(err.status, 500)
        assert.equal(err.message, "postPrompt failed 500")
        return true
      }
    )
    assert.throws(
      () => comfy.requireOk(null, "pollHistory"),
      /pollHistory failed undefined/
    )
  })

  it("readJson accepts a method or a property (expected)", async () => {
    assert.deepEqual(comfy.readJson({ json: { a: 1 } }), { a: 1 })
    assert.deepEqual(await comfy.readJson({ json: () => Promise.resolve({ a: 2 }) }), {
      a: 2,
    })
    assert.equal(comfy.readJson(null), null)
    assert.equal(comfy.readJson({}), undefined)
  })

  it("readBytes accepts arrayBuffer, bytes, or a body (edge)", async () => {
    const png = pngBytes(1, 1)
    const fromBuffer = await comfy.readBytes({
      arrayBuffer: () => Promise.resolve(png.buffer),
    })
    assert.equal(fromBuffer instanceof Uint8Array, true)
    assert.equal(fromBuffer.length, 24)
    assert.deepEqual(comfy.readBytes({ bytes: [1, 2, 3] }), [1, 2, 3])
    assert.deepEqual(comfy.readBytes({ bytes: () => [4, 5] }), [4, 5])
    assert.deepEqual(comfy.readBytes({ body: [6] }), [6])
    assert.equal(comfy.readBytes(null), null)
    assert.equal(comfy.readBytes({}), null)
  })
})

describe("comfy-client: postPrompt through a fake transport", () => {
  it("posts the graph and returns the parsed body (expected, Node shape)", async () => {
    const sent = []
    const json = await comfy.postPrompt(
      nodeTransport(jsonResponseNode(200, { prompt_id: "p1" }), sent),
      "http://h",
      { "1": {} },
      "tripplanner"
    )
    assert.deepEqual(json, { prompt_id: "p1" })
    assert.equal(sent.length, 1)
    assert.equal(sent[0].url, "http://h/prompt")
  })

  it("works with a synchronous goja transport (expected, goja shape)", () => {
    const sent = []
    const json = comfy.postPrompt(
      gojaTransport(jsonResponseGoja(200, { prompt_id: "p2" }), sent),
      "http://h",
      {},
      "kvp"
    )
    assert.deepEqual(json, { prompt_id: "p2" })
    assert.equal(sent[0].method, "POST")
  })

  it("throws on a failing status (error)", async () => {
    await assert.rejects(
      comfy.postPrompt(nodeTransport(jsonResponseNode(500, {})), "http://h", {}, "c"),
      /postPrompt failed 500/
    )
    assert.throws(
      () => comfy.postPrompt(gojaTransport(undefined), "http://h", {}, "c"),
      /postPrompt failed undefined/
    )
  })

  it("rejects a transport it cannot call (error)", () => {
    assert.throws(() => comfy.postPrompt({}, "http://h", {}, "c"), /transport/)
    assert.throws(() => comfy.postPrompt(null, "http://h", {}, "c"), /transport/)
  })
})

describe("comfy-client: pollHistory through a fake transport", () => {
  it("returns the history body (expected)", async () => {
    const sent = []
    const body = await comfy.pollHistory(
      nodeTransport(jsonResponseNode(200, { p1: { outputs: {} } }), sent),
      "http://h",
      "p1"
    )
    assert.deepEqual(body, { p1: { outputs: {} } })
    assert.equal(sent[0].url, "http://h/history/p1")
  })

  it("passes a timeout when the caller sets one (edge)", () => {
    const sent = []
    comfy.pollHistory(gojaTransport(jsonResponseGoja(200, {}), sent), "http://h", "p1", {
      timeout: 8,
    })
    assert.equal(sent[0].timeout, 8)
  })

  it("throws on a failing status (error)", async () => {
    await assert.rejects(
      comfy.pollHistory(nodeTransport(jsonResponseNode(404, {})), "http://h", "p1"),
      /pollHistory failed 404/
    )
  })
})

describe("comfy-client: fetchView through a fake transport", () => {
  it("returns the image bytes (expected)", async () => {
    const png = pngBytes(8, 4)
    const sent = []
    const bytes = await comfy.fetchView(
      nodeTransport(
        { status: 200, ok: true, arrayBuffer: () => Promise.resolve(png.buffer) },
        sent
      ),
      "http://h",
      { filename: "a.png", subfolder: "", type: "output" }
    )
    assert.deepEqual(comfy.readImageSize(bytes), { width: 8, height: 4 })
    assert.equal(sent[0].binary, true)
  })

  it("returns a plain byte array from a goja transport (edge)", () => {
    const bytes = comfy.fetchView(
      gojaTransport({ statusCode: 200, bytes: [0xff, 0xd8] }),
      "http://h",
      { filename: "a.jpg" }
    )
    assert.deepEqual(bytes, [0xff, 0xd8])
  })

  it("throws on a failing status (error)", async () => {
    await assert.rejects(
      comfy.fetchView(
        nodeTransport({ status: 404, ok: false }),
        "http://h",
        { filename: "a.png" }
      ),
      /fetchView failed 404/
    )
  })
})

describe("comfy-client: history interpretation", () => {
  it("promptIdFrom reads the posted body (expected, edge)", () => {
    assert.equal(comfy.promptIdFrom({ prompt_id: "p1" }), "p1")
    assert.equal(comfy.promptIdFrom({ prompt_id: 7 }), "7")
    assert.equal(comfy.promptIdFrom({}), "")
    assert.equal(comfy.promptIdFrom(null), "")
    assert.equal(comfy.promptIdFrom({ prompt_id: "" }), "")
  })

  it("historyRecord picks the record for the prompt (expected, edge)", () => {
    assert.deepEqual(comfy.historyRecord({ p1: { outputs: {} } }, "p1"), { outputs: {} })
    assert.equal(comfy.historyRecord({ p1: {} }, "p2"), null)
    assert.equal(comfy.historyRecord(null, "p1"), null)
    assert.equal(comfy.historyRecord({ p1: {} }, ""), null)
  })

  it("historyIsError reads the body error and the record status (error)", () => {
    assert.equal(comfy.historyIsError({ error: "boom" }, null), true)
    assert.equal(comfy.historyIsError({}, { status: { status_str: "error" } }), true)
    assert.equal(comfy.historyIsError({}, { status: { status_str: "success" } }), false)
    assert.equal(comfy.historyIsError({}, {}), false)
    assert.equal(comfy.historyIsError(null, null), false)
    assert.equal(comfy.historyIsError(null, "nope"), false)
  })

  it("historyIsFinished reads completed and status_str (expected, edge)", () => {
    assert.equal(comfy.historyIsFinished({ status: { completed: true } }), true)
    assert.equal(comfy.historyIsFinished({ status: { status_str: "success" } }), true)
    assert.equal(comfy.historyIsFinished({ status: { status_str: "running" } }), false)
    assert.equal(comfy.historyIsFinished({ status: "no" }), false)
    assert.equal(comfy.historyIsFinished({}), false)
    assert.equal(comfy.historyIsFinished(null), false)
  })

  it("firstImageFromOutputs normalizes the first image (expected, edge)", () => {
    assert.deepEqual(
      comfy.firstImageFromOutputs({
        "7": { images: [] },
        "8": { images: [{ filename: "a.png", subfolder: "s", type: "temp" }] },
      }),
      { filename: "a.png", subfolder: "s", type: "temp" }
    )
    assert.deepEqual(
      comfy.firstImageFromOutputs({ "8": { images: [{ filename: "a.png" }] } }),
      { filename: "a.png", subfolder: "", type: "output" }
    )
    assert.deepEqual(
      comfy.firstImageFromOutputs({ "8": { images: [{ filename: "a.png", type: "" }] } }),
      { filename: "a.png", subfolder: "", type: "output" }
    )
    assert.equal(comfy.firstImageFromOutputs({ "8": { images: [{}] } }), null)
    assert.equal(comfy.firstImageFromOutputs({ "8": { images: [null] } }), null)
    assert.equal(comfy.firstImageFromOutputs({ "8": { images: "no" } }), null)
    assert.equal(comfy.firstImageFromOutputs({ "8": null }), null)
    assert.equal(comfy.firstImageFromOutputs({}), null)
    assert.equal(comfy.firstImageFromOutputs(null), null)
    assert.equal(comfy.firstImageFromOutputs("no"), null)
  })

  it("parseHistory returns the image, the error, or null (expected, error, edge)", () => {
    assert.deepEqual(
      comfy.parseHistory(
        { p1: { outputs: { "9": { images: [{ filename: "a.png" }] } } } },
        "p1"
      ),
      { filename: "a.png", subfolder: "", type: "output" }
    )
    assert.deepEqual(
      comfy.parseHistory({ p1: { status: { status_str: "error", messages: "bad" } } }, "p1"),
      { error: "bad" }
    )
    assert.deepEqual(
      comfy.parseHistory({ p1: { status: { status_str: "error" } } }, "p1"),
      { error: "comfy error" }
    )
    assert.deepEqual(
      comfy.parseHistory({ outputs: { "9": {} }, error: "late" }),
      { error: "late" }
    )
    assert.equal(comfy.parseHistory({ p1: {} }, "p1"), null)
    assert.equal(comfy.parseHistory({ p1: { outputs: {} } }, "p1"), null)
    assert.equal(comfy.parseHistory(null), null)
    assert.equal(comfy.parseHistory("no"), null)
  })
})

describe("comfy-client: byte helpers", () => {
  it("toByteArray accepts strings, buffers, and array-likes (expected, edge)", () => {
    assert.deepEqual(comfy.toByteArray("AB"), [65, 66])
    assert.deepEqual(comfy.toByteArray(Uint8Array.from([1, 2])), [1, 2])
    assert.deepEqual(comfy.toByteArray([3, 4]), [3, 4])
    assert.deepEqual(comfy.toByteArray(null), [])
    assert.deepEqual(comfy.toByteArray(undefined), [])
    assert.deepEqual(comfy.toByteArray({}), [])
  })

  it("detectMime reads the magic bytes (expected, edge, error)", () => {
    assert.equal(comfy.detectMime([0xff, 0xd8, 0xff]), "image/jpeg")
    assert.equal(comfy.detectMime([0x89, 0x50, 0x4e, 0x47]), "image/png")
    assert.equal(comfy.detectMime([0x89, 0x50]), "")
    assert.equal(comfy.detectMime([0x00, 0x01]), "")
    assert.equal(comfy.detectMime([1]), "")
    assert.equal(comfy.detectMime(null), "")
  })

  it("readImageSize reads PNG, JPEG, and WebP headers (expected, edge)", () => {
    assert.deepEqual(comfy.readImageSize(pngBytes(8, 4)), { width: 8, height: 4 })

    // Two segments: the scan must step over APP0 before it reads SOF0.
    const jpeg = Uint8Array.from([
      0xff, 0xd8, 0xff, 0xe0, 0x00, 0x04, 0x00, 0x00, 0xff, 0xc0, 0x00, 0x0b,
      0x08, 0x00, 0x10, 0x00, 0x20, 0x00, 0x00,
    ])
    assert.deepEqual(comfy.readImageSize(jpeg), { width: 32, height: 16 })

    const jpegSof1 = new Uint8Array(20)
    jpegSof1.set([0xff, 0xd8, 0xff, 0xc1, 0x00, 0x11, 0x08, 0x00, 6, 0x00, 7], 0)
    assert.deepEqual(comfy.readImageSize(jpegSof1), { width: 7, height: 6 })

    const jpegSof2 = new Uint8Array(20)
    jpegSof2.set([0xff, 0xd8, 0xff, 0xc2, 0x00, 0x11, 0x08, 0x00, 4, 0x00, 5], 0)
    assert.deepEqual(comfy.readImageSize(jpegSof2), { width: 5, height: 4 })

    const webp = new Uint8Array(30)
    webp.set([0x52, 0x49, 0x46, 0x46], 0)
    webp.set([0x57, 0x45, 0x42, 0x50], 8)
    webp.set([0x56, 0x50, 0x38, 0x58], 12)
    webp[24] = 9
    webp[27] = 4
    assert.deepEqual(comfy.readImageSize(webp), { width: 10, height: 5 })

    const vp8 = new Uint8Array(30)
    vp8.set([0x52, 0x49, 0x46, 0x46], 0)
    vp8.set([0x57, 0x45, 0x42, 0x50], 8)
    vp8.set([0x56, 0x50, 0x38, 0x20], 12)
    vp8.set([0x9d, 0x01, 0x2a], 20)
    vp8[23] = 3
    vp8[25] = 2
    assert.deepEqual(comfy.readImageSize(vp8), { width: 3, height: 2 })

    const vp8l = new Uint8Array(30)
    vp8l.set([0x52, 0x49, 0x46, 0x46], 0)
    vp8l.set([0x57, 0x45, 0x42, 0x50], 8)
    vp8l.set([0x56, 0x50, 0x38, 0x4c], 12)
    const bits = (4 - 1) | ((6 - 1) << 14)
    vp8l[21] = bits & 0xff
    vp8l[22] = (bits >> 8) & 0xff
    vp8l[23] = (bits >> 16) & 0xff
    vp8l[24] = (bits >> 24) & 0xff
    assert.deepEqual(comfy.readImageSize(vp8l), { width: 4, height: 6 })
  })

  it("readImageSize returns null for anything it cannot read (error, boundary)", () => {
    assert.equal(comfy.readImageSize(new Uint8Array([1, 2, 3])), null)
    assert.equal(comfy.readImageSize(null), null)
    assert.equal(comfy.readImageSize(Uint8Array.from([0xff, 0xd8, 0x00])), null)
    // A segment that steps onto a byte that is not a marker stops the scan.
    assert.equal(
      comfy.readImageSize(
        Uint8Array.from([
          0xff, 0xd8, 0xff, 0xe0, 0x00, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00,
          0x00, 0x00,
        ])
      ),
      null
    )
    const shortWebp = new Uint8Array(16)
    shortWebp.set([0x52, 0x49, 0x46, 0x46], 0)
    shortWebp.set([0x57, 0x45, 0x42, 0x50], 8)
    shortWebp.set([0x56, 0x50, 0x38, 0x58], 12)
    assert.equal(comfy.readImageSize(shortWebp), null)
    const shortVp8l = new Uint8Array(24)
    shortVp8l.set([0x52, 0x49, 0x46, 0x46], 0)
    shortVp8l.set([0x57, 0x45, 0x42, 0x50], 8)
    shortVp8l.set([0x56, 0x50, 0x38, 0x4c], 12)
    assert.equal(comfy.readImageSize(shortVp8l), null)
    const badTag = new Uint8Array(30)
    badTag.set([0x52, 0x49, 0x46, 0x46], 0)
    badTag.set([0x57, 0x45, 0x42, 0x50], 8)
    badTag.set([0x56, 0x50, 0x39, 0x39], 12)
    assert.equal(comfy.readImageSize(badTag), null)
    const vp8NoSync = new Uint8Array(30)
    vp8NoSync.set([0x52, 0x49, 0x46, 0x46], 0)
    vp8NoSync.set([0x57, 0x45, 0x42, 0x50], 8)
    vp8NoSync.set([0x56, 0x50, 0x38, 0x20], 12)
    assert.equal(comfy.readImageSize(vp8NoSync), null)
  })
})

describe("comfy-client: graph slots", () => {
  const template = {
    "1": { class_type: "CheckpointLoaderSimple", inputs: {} },
    "2": { class_type: "CLIPTextEncode", _meta: { title: "positive" }, inputs: {} },
    "3": { class_type: "CLIPTextEncode", _meta: { title: "negative" } },
    "4": { class_type: "EmptyLatentImage", inputs: {} },
    "5": { class_type: "KSampler", inputs: {} },
    "6": { class_type: "LoraLoader", inputs: {} },
  }

  it("fills every slot the caller supplies (expected)", () => {
    const graph = comfy.buildGraph(template, {
      prompt: "a port",
      negative: "no text",
      seed: 42,
      width: 768,
      height: 512,
      steps: 24,
      cfg: 6,
      sampler: "dpmpp_2m",
      lora: "style.safetensors",
    })
    assert.equal(graph["2"].inputs.text, "a port")
    assert.equal(graph["3"].inputs.text, "no text")
    assert.equal(graph["5"].inputs.seed, 42)
    assert.equal(graph["5"].inputs.steps, 24)
    assert.equal(graph["5"].inputs.cfg, 6)
    assert.equal(graph["5"].inputs.sampler_name, "dpmpp_2m")
    assert.equal(graph["4"].inputs.width, 768)
    assert.equal(graph["4"].inputs.height, 512)
    assert.equal(graph["6"].inputs.lora_name, "style.safetensors")
    assert.equal(template["2"].inputs.text, undefined)
  })

  it("leaves optional slots alone (edge)", () => {
    const graph = comfy.buildGraph(template, {
      prompt: "p",
      negative: "n",
      seed: 1,
      width: 8,
      height: 8,
    })
    assert.equal("steps" in graph["5"].inputs, false)
    assert.equal("cfg" in graph["5"].inputs, false)
    assert.equal("sampler_name" in graph["5"].inputs, false)
    assert.equal("lora_name" in graph["6"].inputs, false)
  })

  it("names the missing slot (error)", () => {
    assert.throws(() => comfy.buildGraph(null, {}), /missing graph slot: template/)
    assert.throws(() => comfy.buildGraph("no", {}), /missing graph slot: template/)
    assert.throws(
      () => comfy.buildGraph({ "1": { class_type: "KSampler", inputs: {} } }, { seed: 1 }),
      /missing graph slot: positive/
    )
  })
})

describe("comfy-client: the vendored copy tracks the source of truth", () => {
  it("names the source of truth and the vendored target (expected)", () => {
    const paths = defaultPaths()
    assert.equal(path.basename(paths.sourcePath), "comfy-client.js")
    assert.equal(
      paths.sourcePath.replace(/\\/g, "/").endsWith("kvp-shared/ai/js/comfy-client/comfy-client.js"),
      true
    )
    assert.equal(
      path.resolve(paths.targetPath),
      path.resolve(root, "kit", "vendor", "comfy-client.cjs")
    )
  })

  it("normalizes line endings before it hashes (edge)", () => {
    assert.equal(normalizeText("a\r\nb"), "a\nb")
    assert.equal(normalizeText(""), "")
    assert.equal(sourceHash("a\r\nb"), sourceHash("a\nb"))
    assert.notEqual(sourceHash("a"), sourceHash("b"))
    assert.equal(sourceHash("a").length, 64)
  })

  it("renders a header the check can read back (expected)", () => {
    const text = renderVendored("var a = 1\n")
    const parsed = parseVendored(text)
    assert.equal(parsed.body, "var a = 1\n")
    assert.equal(parsed.hash, sourceHash("var a = 1\n"))
    assert.match(parsed.header, /DO NOT EDIT/)
    assert.match(parsed.header, /sync-comfy-client\.mjs --write/)
  })

  it("names the regenerate command each application uses (edge)", () => {
    const text = renderVendored("var a = 1\n", { regenerate: "pwsh sync.ps1 -Write" })
    assert.match(parseVendored(text).header, /pwsh sync\.ps1 -Write/)
    assert.equal(parseVendored(text).hash, sourceHash("var a = 1\n"))
  })

  it("reports a missing or mangled header (error)", () => {
    assert.equal(parseVendored("var a = 1\n").hash, "")
    assert.equal(parseVendored("/**\n * no hash\n */\nvar a = 1\n").hash, "")
    assert.equal(parseVendored("").body, "")
  })

  it("the checked-in vendored copy matches the source of truth (expected)", () => {
    const paths = defaultPaths()
    if (!fs.existsSync(paths.sourcePath)) {
      const parsed = parseVendored(fs.readFileSync(paths.targetPath, "utf8"))
      assert.equal(parsed.hash.length, 64)
      return
    }
    const result = checkTarget(paths)
    assert.deepEqual(result.issues, [])
    assert.equal(result.ok, true)
  })

  it("fails closed on drift and on a missing file (error)", () => {
    const dir = fs.mkdtempSync(path.join(os.tmpdir(), "comfy-sync-"))
    try {
      const sourcePath = path.join(dir, "comfy-client.js")
      const targetPath = path.join(dir, "vendor", "comfy-client.cjs")
      fs.writeFileSync(sourcePath, "var a = 1\n", "utf8")

      const missingSource = checkTarget({
        sourcePath: path.join(dir, "nope.js"),
        targetPath,
      })
      assert.equal(missingSource.ok, false)
      assert.match(missingSource.issues[0], /missing source/)

      const missingTarget = checkTarget({ sourcePath, targetPath })
      assert.equal(missingTarget.ok, false)
      assert.match(missingTarget.issues[0], /missing vendored copy/)

      const logs = []
      const errs = []
      const wrote = runSync({
        paths: { sourcePath, targetPath },
        write: true,
        log: (m) => logs.push(m),
        error: (m) => errs.push(m),
      })
      assert.equal(wrote, 0)
      assert.equal(errs.length, 0)
      assert.match(logs[0], /^OK sync-comfy-client/)
      assert.equal(checkTarget({ sourcePath, targetPath }).ok, true)

      fs.writeFileSync(sourcePath, "var a = 2\n", "utf8")
      const drifted = checkTarget({ sourcePath, targetPath })
      assert.equal(drifted.ok, false)
      assert.match(drifted.issues.join(" "), /content hash diverge/)

      const failLogs = []
      const failErrs = []
      const code = runSync({
        paths: { sourcePath, targetPath },
        write: false,
        log: (m) => failLogs.push(m),
        error: (m) => failErrs.push(m),
      })
      assert.equal(code, 1)
      assert.match(failErrs[0], /^FAIL sync-comfy-client/)

      fs.writeFileSync(targetPath, renderVendored("var a = 2\n").replace(/a = 2/, "a = 3"), "utf8")
      const edited = checkTarget({ sourcePath, targetPath })
      assert.equal(edited.ok, false)
      assert.match(edited.issues.join(" "), /body differs/)
    } finally {
      fs.rmSync(dir, { recursive: true, force: true })
    }
  })

  it("recognizes its own command line (edge)", () => {
    assert.equal(isMainModule(["node", path.join(root, "host/tools", "sync-comfy-client.mjs")]), true)
    assert.equal(isMainModule(["node", "other.mjs"]), false)
    assert.equal(isMainModule(["node"]), false)
    assert.equal(isMainModule(null), false)
  })

  it("refuses to run without the source of truth (error)", () => {
    const errs = []
    const code = runSync({
      paths: { sourcePath: "sadf1sakj:/no/such/comfy-client.js", targetPath: "x" },
      error: (m) => errs.push(m),
    })
    assert.equal(code, 1)
    assert.match(errs[0], /missing source of truth/)
  })

  it("writes to the console when the caller passes no sinks (edge)", () => {
    const logged = []
    const errored = []
    const realLog = console.log
    const realError = console.error
    console.log = (m) => logged.push(m)
    console.error = (m) => errored.push(m)
    try {
      assert.equal(runSync({ paths: defaultPaths() }), 0)
      assert.equal(
        runSync({
          paths: { sourcePath: "sadf1sakj:/no/such/file.js", targetPath: "x" },
        }),
        1
      )
    } finally {
      console.log = realLog
      console.error = realError
    }
    // files=N joined the line when a second vendored library (core-kernel,
    // three files) landed on the same engine: a one-file check that silently
    // became a zero-file check would otherwise still read as OK.
    assert.match(logged[0], /^OK sync-comfy-client files=1 sha256=/)
    assert.match(errored[0], /^FAIL sync-comfy-client/)
  })

  it("uses console by default and reads KVP_SHARED_ROOT (edge)", () => {
    const previous = process.env.KVP_SHARED_ROOT
    try {
      const elsewhere = path.join(os.tmpdir(), "elsewhere-kvp")
      process.env.KVP_SHARED_ROOT = elsewhere
      const paths = defaultPaths()
      assert.equal(
        paths.sourcePath.replace(/\\/g, "/").startsWith(elsewhere.replace(/\\/g, "/")),
        true
      )
    } finally {
      if (previous === undefined) delete process.env.KVP_SHARED_ROOT
      else process.env.KVP_SHARED_ROOT = previous
    }
  })
})

describe("comfy-client: the two applications hold the same library text", () => {
  it("TripPlanner's provider delegates to the vendored copy (expected)", () => {
    const require = createRequire(import.meta.url)
    const provider = require(path.join(root, "kit", "vendor", "comfy-client.cjs"))
    assert.equal(typeof provider.postPrompt, "function")
    assert.equal(provider.LIB_NAME, "comfy-client")
    assert.match(provider.LIB_VERSION, /^\d+\.\d+\.\d+$/)
  })

  it("the library performs no I/O of its own (boundary)", () => {
    const paths = defaultPaths()
    const raw = fs.existsSync(paths.sourcePath)
      ? fs.readFileSync(paths.sourcePath, "utf8")
      : parseVendored(fs.readFileSync(paths.targetPath, "utf8")).body
    const code = raw
      .replace(/\/\*[\s\S]*?\*\//g, "")
      .replace(/^\s*\/\/.*$/gm, "")
    for (const forbidden of ["$http", "$os", "$app", "require(", "import "]) {
      assert.equal(code.indexOf(forbidden), -1, "library must not contain " + forbidden)
    }
    assert.equal(code.indexOf("async "), -1, "goja: no async functions")
    assert.equal(code.indexOf("=>"), -1, "goja: no arrow functions")
    assert.equal(code.indexOf("`"), -1, "goja: no template literals")
    assert.equal(code.indexOf("...") , -1, "goja: no spread")
  })
})
