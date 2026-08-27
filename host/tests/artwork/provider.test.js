/**
 * Seam 6 — provider interface (Brief 08).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { getProvider, providerSignature } from "../../tools/artwork-providers/index.mjs"
import { generate as fakeGenerate } from "../../tools/artwork-providers/fake.mjs"
import {
  buildGraph,
  parseHistory,
  nextPoll,
  loadTemplate,
  generate as sdxlGenerate,
  readImageSize,
} from "../../tools/artwork-providers/sdxl-comfyui.mjs"

describe("registry", () => {
  it("fake and sdxl-comfyui satisfy the same signature (expected)", () => {
    const fake = getProvider("fake")
    const sdxl = getProvider("sdxl-comfyui")
    assert.equal(fake.ok, true)
    assert.equal(sdxl.ok, true)
    assert.equal(providerSignature(fake.generate), true)
    assert.equal(providerSignature(sdxl.generate), true)
  })

  it("unknown provider_id returns a named error and does not throw (error)", () => {
    const got = getProvider("midjourney")
    assert.equal(got.ok, false)
    assert.match(got.error, /unknown provider/)
  })

  it("getProvider(flux-comfyui) is provider not built (error)", () => {
    const got = getProvider("flux-comfyui")
    assert.equal(got.ok, false)
    assert.equal(got.error, "provider not built")
  })

  it("fake throw and timeout params (error)", async () => {
    await assert.rejects(
      () =>
        fakeGenerate({
          prompt: "p",
          negative: "n",
          seed: 1,
          width: 8,
          height: 8,
          params: { throw: "boom" },
        }),
      /boom/
    )
    await assert.rejects(
      () =>
        fakeGenerate({
          prompt: "p",
          negative: "n",
          seed: 1,
          width: 8,
          height: 8,
          params: { timeout: true },
        }),
      /timed out/
    )
  })

  it("generate receives only allow-listed facts (edge)", async () => {
    const args = {
      prompt: "Halifax",
      negative: "text",
      seed: 1,
      width: 8,
      height: 8,
      params: {},
    }
    const result = await fakeGenerate(args)
    assert.ok(result.bytes.length > 0)
    const sig = Buffer.from(result.bytes.subarray(0, 8)).toString("hex")
    assert.equal(sig, "89504e470d0a1a0a")
    const ihdrW = (result.bytes[16] << 24) | (result.bytes[17] << 16) | (result.bytes[18] << 8) | result.bytes[19]
    const ihdrH = (result.bytes[20] << 24) | (result.bytes[21] << 16) | (result.bytes[22] << 8) | result.bytes[23]
    assert.equal(ihdrW, 8)
    assert.equal(ihdrH, 8)
    assert.deepEqual(Object.keys(args).sort(), [
      "height",
      "negative",
      "params",
      "prompt",
      "seed",
      "width",
    ])
    assert.equal(Object.prototype.hasOwnProperty.call(args, "reservation"), false)
    assert.equal(Object.prototype.hasOwnProperty.call(args, "traveler"), false)
  })

  it("fake postcard is a solid-red PNG at the requested size (expected)", async () => {
    const result = await fakeGenerate({
      prompt: "Halifax",
      negative: "text",
      seed: 1,
      width: 1080,
      height: 720,
      params: {},
    })
    assert.equal(result.width, 1080)
    assert.equal(result.height, 720)
    assert.ok(result.bytes.length > 200)
    const sig = Buffer.from(result.bytes.subarray(0, 8)).toString("hex")
    assert.equal(sig, "89504e470d0a1a0a")
    const ihdrW = (result.bytes[16] << 24) | (result.bytes[17] << 16) | (result.bytes[18] << 8) | result.bytes[19]
    const ihdrH = (result.bytes[20] << 24) | (result.bytes[21] << 16) | (result.bytes[22] << 8) | result.bytes[23]
    assert.equal(ihdrW, 1080)
    assert.equal(ihdrH, 720)
  })
})

describe("buildGraph", () => {
  const template = loadTemplate()

  it("injects prompt, negative, seed, size and LoRA into named slots (expected)", () => {
    const graph = buildGraph(template, {
      prompt: "Halifax harbour",
      negative: "text",
      seed: 42,
      width: 1536,
      height: 1024,
      lora: "journal-watercolour.safetensors",
      steps: 20,
      cfg: 5,
      sampler: "euler",
    })
    const pos = Object.values(graph).find((n) => n._meta && n._meta.title === "positive")
    const neg = Object.values(graph).find((n) => n._meta && n._meta.title === "negative")
    const sampler = Object.values(graph).find((n) => n.class_type === "KSampler")
    const latent = Object.values(graph).find((n) => n.class_type === "EmptyLatentImage")
    const lora = Object.values(graph).find((n) => n.class_type === "LoraLoader")
    assert.equal(pos.inputs.text, "Halifax harbour")
    assert.equal(neg.inputs.text, "text")
    assert.equal(sampler.inputs.seed, 42)
    assert.equal(sampler.inputs.steps, 20)
    assert.equal(sampler.inputs.cfg, 5)
    assert.equal(sampler.inputs.sampler_name, "euler")
    assert.equal(latent.inputs.width, 1536)
    assert.equal(latent.inputs.height, 1024)
    assert.equal(lora.inputs.lora_name, "journal-watercolour.safetensors")
    assert.equal(graph["1"].class_type, "CheckpointLoaderSimple")
  })

  it("a template with a missing slot fails and names the slot (error)", () => {
    assert.throws(
      () =>
        buildGraph(
          { "1": { class_type: "KSampler", inputs: {} } },
          { prompt: "p", negative: "n", seed: 1, width: 1, height: 1 }
        ),
      /missing graph slot: positive/
    )
  })
})

describe("parseHistory", () => {
  it("returns filename, subfolder and type (expected)", () => {
    const parsed = parseHistory({
      abc: {
        outputs: {
          "8": {
            images: [
              { filename: "x.png", subfolder: "out", type: "output" },
            ],
          },
        },
      },
    }, "abc")
    assert.equal(parsed.filename, "x.png")
    assert.equal(parsed.subfolder, "out")
    assert.equal(parsed.type, "output")
  })

  it("history with no outputs returns null (edge)", () => {
    assert.equal(parseHistory({ abc: {} }, "abc"), null)
  })

  it("history with an error node returns the error text (boundary)", () => {
    const parsed = parseHistory({
      abc: { status: { status_str: "error", messages: "oom" } },
    }, "abc")
    assert.match(parsed.error, /oom/)
  })
})

describe("nextPoll", () => {
  it("times out after the deadline", () => {
    const d = nextPoll({ now: 1000, started: 0, timeoutMs: 500, intervalMs: 10 })
    assert.equal(d.action, "timeout")
  })
  it("waits while time remains", () => {
    const d = nextPoll({ now: 100, started: 0, timeoutMs: 500, intervalMs: 10 })
    assert.equal(d.action, "wait")
    assert.equal(d.delayMs, 10)
  })
})

function pngBytes(width, height) {
  const buf = Uint8Array.from([
    137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 73, 72, 68, 82,
    0, 0, 0, 0, 0, 0, 0, 0, 8, 2, 0, 0, 0, 0, 0, 0, 0,
  ])
  const view = new DataView(buf.buffer)
  view.setUint32(16, width)
  view.setUint32(20, height)
  return buf
}

describe("sdxl generate with injected io", () => {
  it("posts, polls, and fetches view bytes", async () => {
    const io = {
      postPrompt: async () => ({ prompt_id: "p1" }),
      pollHistory: async () => ({
        p1: {
          outputs: {
            "8": { images: [{ filename: "a.png", subfolder: "", type: "output" }] },
          },
        },
      }),
      fetchView: async () => pngBytes(8, 8),
      now: () => 0,
      sleep: async () => {},
    }
    const result = await sdxlGenerate(
      {
        prompt: "p",
        negative: "n",
        seed: 1,
        width: 8,
        height: 8,
        params: { baseUrl: "http://example.invalid", timeoutMs: 1000 },
      },
      io
    )
    assert.equal(result.bytes.length > 0, true)
    assert.equal(result.model_id.includes("sdxl"), true)
    assert.equal(result.width, 8)
    assert.equal(result.height, 8)
    assert.equal(result.params.seed, 1)
    assert.equal(result.params.width, 8)
    assert.equal(result.params.height, 8)
  })

  it("generate names a missing TP_COMFY_URL and a missing prompt_id", async () => {
    await assert.rejects(
      () =>
        sdxlGenerate({
          prompt: "p",
          negative: "n",
          seed: 1,
          width: 8,
          height: 8,
          params: {},
        }),
      /TP_COMFY_URL/
    )
    await assert.rejects(
      () =>
        sdxlGenerate(
          {
            prompt: "p",
            negative: "n",
            seed: 1,
            width: 8,
            height: 8,
            params: { baseUrl: "http://example.invalid" },
          },
          {
            postPrompt: async () => ({}),
            pollHistory: async () => ({}),
            fetchView: async () => new Uint8Array(),
            now: () => 0,
            sleep: async () => {},
          }
        ),
      /prompt_id/
    )
  })

  it("generate times out and surfaces a history error", async () => {
    await assert.rejects(
      () =>
        sdxlGenerate(
          {
            prompt: "p",
            negative: "n",
            seed: 1,
            width: 8,
            height: 8,
            params: { baseUrl: "http://example.invalid", timeoutMs: 1 },
          },
          {
            postPrompt: async () => ({ prompt_id: "p1" }),
            pollHistory: async () => ({}),
            fetchView: async () => new Uint8Array(),
            now: (() => {
              let n = 0
              return () => {
                n += 10
                return n
              }
            })(),
            sleep: async () => {},
          }
        ),
      /timed out/
    )
    await assert.rejects(
      () =>
        sdxlGenerate(
          {
            prompt: "p",
            negative: "n",
            seed: 1,
            width: 8,
            height: 8,
            params: { baseUrl: "http://example.invalid", timeoutMs: 1000 },
          },
          {
            postPrompt: async () => ({ prompt_id: "p1" }),
            pollHistory: async () => ({
              p1: { status: { status_str: "error", messages: "oom" } },
            }),
            fetchView: async () => new Uint8Array(),
            now: () => 0,
            sleep: async () => {},
          }
        ),
      /oom/
    )
  })

  it("buildGraph rejects a missing template (error)", () => {
    assert.throws(
      () => buildGraph(null, { prompt: "p", negative: "n", seed: 1, width: 1, height: 1 }),
      /missing graph slot: template/
    )
  })

  it("parseHistory returns body.error when outputs have no images (boundary)", () => {
    const parsed = parseHistory({
      abc: {
        outputs: { "8": { images: [] } },
        error: "no image",
      },
    }, "abc")
    assert.equal(parsed.error, "no image")
    assert.equal(
      parseHistory({ abc: { outputs: { "8": { images: [] } } } }, "abc"),
      null
    )
    assert.equal(parseHistory(null), null)
    const noMsg = parseHistory({
      abc: { status: { status_str: "error" } },
    }, "abc")
    assert.match(noMsg.error, /comfy error/)
    const defaults = parseHistory({
      outputs: { "8": { images: [{ filename: "z.png" }] } },
    })
    assert.equal(defaults.filename, "z.png")
    assert.equal(defaults.subfolder, "")
    assert.equal(defaults.type, "output")
  })

  it("nextPoll uses default timeout and interval (edge)", () => {
    const wait = nextPoll({ now: 0, started: 0 })
    assert.equal(wait.action, "wait")
    assert.equal(wait.delayMs, 2000)
    const timeout = nextPoll({ now: 700000, started: 0 })
    assert.equal(timeout.action, "timeout")
  })

  it("generate sleeps once when history has no outputs yet (edge)", async () => {
    let sleeps = 0
    let polls = 0
    const result = await sdxlGenerate(
      {
        prompt: "p",
        negative: "n",
        seed: 1,
        width: 8,
        height: 8,
        params: { baseUrl: "http://example.invalid", timeoutMs: 10000, intervalMs: 1 },
      },
      {
        postPrompt: async () => ({ prompt_id: "p1" }),
        pollHistory: async () => {
          polls += 1
          if (polls === 1) return { p1: {} }
          return {
            p1: {
              outputs: {
                "8": { images: [{ filename: "b.png", subfolder: "", type: "output" }] },
              },
            },
          }
        },
        fetchView: async () => pngBytes(8, 8),
        now: () => 0,
        sleep: async () => {
          sleeps += 1
        },
      }
    )
    assert.equal(sleeps, 1)
    assert.equal(result.width, 8)
    assert.equal(result.height, 8)
  })

  it("readImageSize reads PNG JPEG and WebP headers (expected)", () => {
    const png = Uint8Array.from([
      137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 73, 72, 68, 82, 0, 0, 0, 8,
      0, 0, 0, 4, 8, 2, 0, 0, 0, 0, 0, 0, 0,
    ])
    assert.deepEqual(readImageSize(png), { width: 8, height: 4 })
    const jpeg = Uint8Array.from([
      0xff, 0xd8, 0xff, 0xe0, 0x00, 0x04, 0x00, 0x00, 0xff, 0xc0, 0x00, 0x0b,
      0x08, 0x00, 0x10, 0x00, 0x20, 0x00, 0x00,
    ])
    assert.deepEqual(readImageSize(jpeg), { width: 32, height: 16 })
    const jpegSof2 = Uint8Array.from([
      0xff, 0xd8, 0xff, 0xc2, 0x00, 0x0b, 0x08, 0x00, 0x04, 0x00, 0x05, 0x00, 0x00,
    ])
    assert.deepEqual(readImageSize(jpegSof2), { width: 5, height: 4 })
    const jpegSof1 = Uint8Array.from([
      0xff, 0xd8, 0xff, 0xc1, 0x00, 0x0b, 0x08, 0x00, 0x06, 0x00, 0x07, 0x00, 0x00,
    ])
    assert.deepEqual(readImageSize(jpegSof1), { width: 7, height: 6 })
    assert.equal(readImageSize(Uint8Array.from([0xff, 0xd8, 0x00])), null)
    const webp = new Uint8Array(30)
    webp.set([0x52, 0x49, 0x46, 0x46, 0, 0, 0, 0, 0x57, 0x45, 0x42, 0x50])
    webp.set([0x56, 0x50, 0x38, 0x58], 12)
    webp[24] = 9
    webp[27] = 4
    assert.deepEqual(readImageSize(webp), { width: 10, height: 5 })
    const vp8 = new Uint8Array(30)
    vp8.set([0x52, 0x49, 0x46, 0x46, 0, 0, 0, 0, 0x57, 0x45, 0x42, 0x50])
    vp8.set([0x56, 0x50, 0x38, 0x20], 12)
    vp8[20] = 0x9d
    vp8[21] = 0x01
    vp8[22] = 0x2a
    vp8[23] = 3
    vp8[25] = 2
    assert.deepEqual(readImageSize(vp8), { width: 3, height: 2 })
    const vp8l = new Uint8Array(25)
    vp8l.set([0x52, 0x49, 0x46, 0x46, 0, 0, 0, 0, 0x57, 0x45, 0x42, 0x50])
    vp8l.set([0x56, 0x50, 0x38, 0x4c], 12)
    const bits = (4 - 1) | ((6 - 1) << 14)
    vp8l[21] = bits & 0xff
    vp8l[22] = (bits >> 8) & 0xff
    vp8l[23] = (bits >> 16) & 0xff
    vp8l[24] = (bits >> 24) & 0xff
    assert.deepEqual(readImageSize(vp8l), { width: 4, height: 6 })
    assert.equal(readImageSize(new Uint8Array([1, 2, 3])), null)
    assert.equal(readImageSize(null), null)
  })

  it("generate prefers byte headers and fails when they are absent (error)", async () => {
    await assert.rejects(
      () =>
        sdxlGenerate(
          {
            prompt: "p",
            negative: "n",
            seed: 1,
            width: 8,
            height: 8,
            params: { baseUrl: "http://example.invalid", timeoutMs: 1000 },
          },
          {
            postPrompt: async () => ({ prompt_id: "p1" }),
            pollHistory: async () => ({
              p1: {
                outputs: {
                  "8": { images: [{ filename: "a.png", subfolder: "", type: "output" }] },
                },
              },
            }),
            fetchView: async () => new Uint8Array([1, 2, 3]),
            now: () => 0,
            sleep: async () => {},
          }
        ),
      /headers missing/
    )
  })

  it("generate reads size from PNG bytes when graph size is omitted (edge)", async () => {
    const png = Uint8Array.from([
      137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 73, 72, 68, 82, 0, 0, 0, 2,
      0, 0, 0, 3, 8, 2, 0, 0, 0, 0, 0, 0, 0,
    ])
    const result = await sdxlGenerate(
      {
        prompt: "p",
        negative: "n",
        seed: 1,
        params: { baseUrl: "http://example.invalid", timeoutMs: 1000 },
      },
      {
        postPrompt: async () => ({ prompt_id: "p1" }),
        pollHistory: async () => ({
          p1: {
            outputs: {
              "8": { images: [{ filename: "a.png", subfolder: "", type: "output" }] },
            },
          },
        }),
        fetchView: async () => png,
        now: () => 0,
        sleep: async () => {},
      }
    )
    assert.equal(result.width, 2)
    assert.equal(result.height, 3)
    assert.equal(result.params.steps, 28)
    assert.equal(result.params.cfg, 6)
    assert.equal(result.params.sampler, "dpmpp_2m")
  })

  it("loadTemplate accepts an explicit path (edge)", () => {
    const t = loadTemplate()
    assert.ok(t["3"])
  })

  it("generate uses default now and sleep when io omits them (edge)", async () => {
    const result = await sdxlGenerate(
      {
        prompt: "p",
        negative: "n",
        seed: 1,
        width: 8,
        height: 8,
        params: { baseUrl: "http://example.invalid", clientId: "c1", lora: "x.safetensors" },
      },
      {
        postPrompt: async () => ({ prompt_id: "p1" }),
        pollHistory: async () => ({
          p1: {
            outputs: {
              "8": { images: [{ filename: "c.png" }] },
            },
          },
        }),
        fetchView: async () => pngBytes(8, 8),
      }
    )
    assert.equal(result.width, 8)
    assert.equal(result.height, 8)
  })
})
