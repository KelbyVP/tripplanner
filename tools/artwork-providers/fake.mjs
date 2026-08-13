/**
 * Deterministic fake provider for worker tests (Brief 08).
 * generate() matches the sdxl-comfyui signature.
 */
export const PROVIDER_ID = "fake"

function pngWithSize(width, height) {
  // Minimal 1x1 PNG; worker tests pass width/height on the result.
  const bytes = Uint8Array.from([
    137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 73, 72, 68, 82, 0, 0, 0, 1, 0,
    0, 0, 1, 8, 2, 0, 0, 0, 144, 119, 83, 222, 0, 0, 0, 12, 73, 68, 65, 84, 8,
    215, 99, 248, 255, 255, 63, 0, 5, 254, 2, 254, 220, 204, 89, 231, 0, 0, 0,
    0, 73, 69, 78, 68, 174, 66, 96, 130,
  ])
  return bytes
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
