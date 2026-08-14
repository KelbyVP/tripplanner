/**
 * Deterministic fake provider for worker tests (Brief 08).
 * generate() matches the sdxl-comfyui signature.
 */
import { deflateSync } from "node:zlib"

export const PROVIDER_ID = "fake"

function crc32(data) {
  let crc = 0xffffffff
  for (let i = 0; i < data.length; i++) {
    crc ^= data[i]
    for (let j = 0; j < 8; j++) {
      crc = (crc >>> 1) ^ (0xedb88320 & -(crc & 1))
    }
  }
  return (crc ^ 0xffffffff) >>> 0
}

function u32be(n) {
  return Uint8Array.of((n >>> 24) & 255, (n >>> 16) & 255, (n >>> 8) & 255, n & 255)
}

function pngChunk(type, data) {
  const typeBytes = Uint8Array.from(type, (c) => c.charCodeAt(0))
  const body = new Uint8Array(typeBytes.length + data.length)
  body.set(typeBytes, 0)
  body.set(data, typeBytes.length)
  const out = new Uint8Array(12 + data.length)
  out.set(u32be(data.length), 0)
  out.set(body, 4)
  out.set(u32be(crc32(body)), 8 + data.length)
  return out
}

function pngWithSize(width, height) {
  // Solid red PNG at the requested size so a QML hero is visibly filled.
  const w = Math.max(1, width | 0)
  const h = Math.max(1, height | 0)
  const sig = Uint8Array.of(137, 80, 78, 71, 13, 10, 26, 10)
  const ihdr = new Uint8Array(13)
  ihdr.set(u32be(w), 0)
  ihdr.set(u32be(h), 4)
  ihdr[8] = 8
  ihdr[9] = 2
  const stride = 1 + w * 3
  const raw = new Uint8Array(stride * h)
  for (let y = 0; y < h; y++) {
    const row = y * stride
    raw[row] = 0
    for (let x = 0; x < w; x++) {
      const i = row + 1 + x * 3
      raw[i] = 220
      raw[i + 1] = 32
      raw[i + 2] = 32
    }
  }
  const ihdrChunk = pngChunk("IHDR", ihdr)
  const idatChunk = pngChunk("IDAT", deflateSync(raw))
  const iendChunk = pngChunk("IEND", new Uint8Array(0))
  const out = new Uint8Array(
    sig.length + ihdrChunk.length + idatChunk.length + iendChunk.length
  )
  let o = 0
  out.set(sig, o)
  o += sig.length
  out.set(ihdrChunk, o)
  o += ihdrChunk.length
  out.set(idatChunk, o)
  o += idatChunk.length
  out.set(iendChunk, o)
  return out
}

export async function generate({ prompt, negative, seed, width, height, params }) {
  if (params && params.throw) {
    throw new Error(String(params.throw))
  }
  if (params && params.timeout) {
    throw new Error("provider timed out")
  }
  if (params && params.zeroBytes) {
    return {
      bytes: new Uint8Array(0),
      model_id: "fake",
      params: { prompt, negative, seed, width, height },
      width,
      height,
    }
  }
  const w = params && params.wrongSize ? width + 1 : width
  const h = params && params.wrongSize ? height + 1 : height
  return {
    bytes: pngWithSize(w, h),
    model_id: "fake",
    params: { prompt, negative, seed, width: w, height: h },
    width: w,
    height: h,
  }
}
