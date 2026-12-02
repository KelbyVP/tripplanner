/**
 * Ticket 39. Artwork and caption walks are their own types, and the session
 * pump they share is AssetChannelCore. AssetChannel keeps the public calls
 * and forwards them. The three types are friends, the same shape as
 * DayIdentityChannel.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const read = (rel) => readFileSync(join(root, rel), "utf8")

describe("asset channel split", () => {
  it("names AssetChannelCore, ArtworkChannel, and CaptionChannel", () => {
    const header = read("host/AssetChannel.h")
    const cmake = read("host/CMakeLists.txt")
    for (const name of ["AssetChannelCore", "ArtworkChannel", "CaptionChannel"]) {
      assert.match(header, new RegExp("friend class " + name + ";"))
      assert.match(cmake, new RegExp(name + "\\.cpp"))
      assert.match(read("host/" + name + ".h"), new RegExp("class " + name))
      assert.match(read("host/" + name + ".cpp"), new RegExp(name + "::"))
    }
    assert.match(header, /AssetChannelCore m_core\{\*this\};/)
    assert.match(header, /ArtworkChannel m_artwork\{\*this\};/)
    assert.match(header, /CaptionChannel m_captions\{\*this\};/)
  })

  it("forwards the public artwork and caption calls", () => {
    const art = read("host/ArtworkChannel.cpp")
    const cap = read("host/CaptionChannel.cpp")
    const channel = read("host/AssetChannel.cpp")
    assert.match(art, /void ArtworkChannel::ensurePostcard\(\)/)
    assert.match(art, /void AssetChannel::ensurePostcard\(\)\s*\{\s*m_artwork\.ensurePostcard\(\);/)
    assert.match(cap, /void CaptionChannel::startCaption\(/)
    assert.match(cap, /void AssetChannel::ensureHeroCaption\(\)\s*\{\s*m_captions\.ensureHeroCaption\(\);/)
    assert.match(read("host/AssetChannelCore.cpp"), /void AssetChannelCore::resetPipeline\(\)/)
    assert.doesNotMatch(channel, /void AssetChannel::ensurePostcard/)
    assert.doesNotMatch(channel, /void AssetChannel::startCaption/)
    assert.match(channel, /m_artwork\.startHero\(job\)/)
    assert.match(channel, /m_captions\.startCaption\(job\)/)
  })
})
