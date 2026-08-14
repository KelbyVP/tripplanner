/**
 * Seam 8 — deliver converter crop, not stretch (Brief 08).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import {
  convertArgs,
  convertToDeliverWebp,
  findMagick,
} from "../../tools/artwork-convert-image.mjs"

describe("convertArgs", () => {
  it("uses aspect-preserving crop, not stretch (expected)", () => {
    const args = convertArgs("src.bin", "out.webp", { width: 1080, height: 720 })
    assert.deepEqual(args, [
      "src.bin",
      "-resize",
      "1080x720^",
      "-gravity",
      "center",
      "-extent",
      "1080x720",
      "out.webp",
    ])
    assert.equal(args.includes("1080x720!"), false)
  })
})

describe("findMagick", () => {
  it("prefers TP_MAGICK (expected)", () => {
    assert.equal(findMagick({ TP_MAGICK: "C:\\magick.exe" }), "C:\\magick.exe")
  })
})

describe("convertToDeliverWebp", () => {
  it("throws when magick is missing (error)", async () => {
    await assert.rejects(
      () =>
        convertToDeliverWebp(Buffer.from("x"), { width: 10, height: 10 }, {
          magickPath: "",
          env: {},
        }),
      /magick not found/
    )
  })

  it("throws when size is missing (boundary)", async () => {
    await assert.rejects(
      () => convertToDeliverWebp(Buffer.from("x"), {}, { magickPath: "magick" }),
      /width and height/
    )
  })

  it("passes crop args to magick (expected)", async () => {
    let seen
    await assert.rejects(
      () =>
        convertToDeliverWebp(Buffer.from("png"), { width: 20, height: 10 }, {
          magickPath: "magick",
          spawnSync: (bin, args) => {
            seen = { bin, args }
            return { status: 1, stderr: "no decode" }
          },
        }),
      /magick convert failed/
    )
    assert.equal(seen.bin, "magick")
    assert.ok(seen.args.includes("20x10^"))
    assert.ok(seen.args.includes("-gravity"))
    assert.ok(seen.args.includes("center"))
    assert.ok(seen.args.includes("-extent"))
  })
})
