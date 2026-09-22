/**
 * Resize and encode artwork to the role deliver size as WebP.
 * Requires ImageMagick `magick` on PATH, or TP_MAGICK / opts.magickPath.
 */
import { spawnSync } from "node:child_process"
import fs from "node:fs"
import os from "node:os"
import path from "node:path"

export function findMagick(env = process.env) {
  if (env && env.TP_MAGICK) return env.TP_MAGICK
  const probe = spawnSync("magick", ["-version"], { encoding: "utf8" })
  if (probe.status === 0) return "magick"
  return ""
}

export function convertArgs(src, dest, size) {
  return [
    src,
    "-resize",
    size.width + "x" + size.height + "^",
    "-gravity",
    "center",
    "-extent",
    size.width + "x" + size.height,
    dest,
  ]
}

export async function convertToDeliverWebp(bytes, size, opts) {
  const options = opts || {}
  // An explicit empty magickPath is a miss, not a fallthrough: `||` used to
  // probe PATH and, on a runner that has ImageMagick, convert a .bin and
  // throw "magick convert failed" instead of "magick not found".
  const bin = Object.prototype.hasOwnProperty.call(options, "magickPath")
    ? options.magickPath
    : findMagick(options.env)
  if (!bin) {
    throw new Error("ImageMagick magick not found; cannot convert to WebP")
  }
  if (!size || !size.width || !size.height) {
    throw new Error("convertToDeliverWebp needs deliver width and height")
  }
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "tp-art-conv-"))
  const src = path.join(dir, "src.bin")
  const dest = path.join(dir, "out.webp")
  try {
    fs.writeFileSync(src, bytes)
    const spawn = options.spawnSync || spawnSync
    const r = spawn(bin, convertArgs(src, dest, size), { encoding: "utf8" })
    if (r.status !== 0) {
      throw new Error(
        "magick convert failed: " + String(r.stderr || r.stdout || r.status)
      )
    }
    return fs.readFileSync(dest)
  } finally {
    fs.rmSync(dir, { recursive: true, force: true })
  }
}
