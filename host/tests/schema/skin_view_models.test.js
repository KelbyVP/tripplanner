/**
 * Ticket 42. Skin preferences, the paint gate, pack rows, and shared format
 * helpers are their own types. View models do not call SkinController::instance().
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const read = (rel) => readFileSync(join(root, rel), "utf8")

describe("skin and view-model splits", () => {
  it("keeps look-lock, the skin id, and the paint gate out of the colour properties", () => {
    const skin = read("client/SkinController.cpp")
    const header = read("client/SkinController.h")
    assert.match(skin, /AppMode::lookLock/)
    assert.match(skin, /SkinPreferences\(\)\.save/)
    assert.match(skin, /SkinPreferences\(\)\.load/)
    assert.match(skin, /m_paint\.release/)
    assert.doesNotMatch(skin, /QSettingsStore/)
    assert.match(header, /StartupPaintGate m_paint/)
    assert.match(read("client/AppMode.h"), /lookLock/)
    assert.match(read("client/SkinPreferences.cpp"), /skin\/id/)
  })

  it("stops Today and Leave-by from calling SkinController::instance", () => {
    for (const rel of [
      "features/today/TodayViewModel.cpp",
      "features/leave-by/LeaveByViewModel.cpp",
    ]) {
      const text = read(rel)
      assert.match(text, /skinSurface\(\)/)
      assert.doesNotMatch(text, /SkinController::instance\(/)
    }
    assert.match(read("client/SkinSurface.h"), /SkinController::instance\(\)/)
  })

  it("shares land-day, row checks, and pack rows", () => {
    const formats = read("client/ui/Formats.cpp")
    assert.match(formats, /bool isLandDay/)
    assert.match(formats, /bool rowIsAddressable/)
    assert.match(formats, /splitReason/)
    assert.match(read("features/today/TodayViewModel.cpp"), /Formats::isLandDay/)
    assert.match(read("client/PortsViewModel.cpp"), /Formats::isLandDay/)
    assert.match(read("client/PortsViewModel.cpp"), /Formats::rowIsAddressable/)
    assert.match(read("features/leave-by/LeaveByViewModel.cpp"), /Formats::rowIsAddressable/)
    assert.match(read("client/PackViewModel.cpp"), /PackRowsBuilder::build/)
    assert.doesNotMatch(read("client/PackViewModel.cpp"), /splitReason/)
    const cmake = read("client/CMakeLists.txt")
    assert.match(cmake, /SkinPreferences\.cpp/)
    assert.match(cmake, /ui\/Formats\.cpp/)
    assert.match(cmake, /PackRowsBuilder\.cpp/)
  })
})
