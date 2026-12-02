/**
 * Ticket 42. Override persistence, about text, the active-trip choice, and
 * segment writes are their own types. The colour map stays on SkinCategoryMap.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const read = (rel) => readFileSync(join(root, rel), "utf8")

describe("skin, plan, and frame splits", () => {
  it("stores category overrides apart from the colour map", () => {
    const map = read("client/SkinCategoryMap.cpp")
    const store = read("client/SkinOverrideStore.cpp")
    assert.match(map, /m_store\.load\(/)
    assert.match(map, /m_store\.save\(/)
    assert.match(map, /defaultSkinId/)
    assert.match(map, /leaveByScreen/)
    assert.doesNotMatch(map, /JsonFileStore/)
    assert.match(store, /JsonFileStore::write/)
    assert.match(store, /JsonFileStore::read/)
    assert.match(store, /category-map\.json/)
    assert.match(read("client/SkinOverrideStore.h"), /class SkinOverrideStore/)
    assert.match(read("client/CMakeLists.txt"), /SkinOverrideStore\.cpp/)
  })

  it("moves about text and the active-trip choice out of the gate", () => {
    const gate = read("client/TripGateViewModel.cpp")
    const header = read("client/TripGateViewModel.h")
    const about = read("client/AboutViewModel.cpp")
    assert.match(about, /applicationVersion/)
    assert.match(about, /TP_APP_VERSION/)
    assert.match(about, /Version /)
    assert.doesNotMatch(gate, /applicationVersion/)
    assert.doesNotMatch(gate, /TP_APP_VERSION/)
    assert.match(header, /AboutViewModel m_about/)
    assert.match(header, /IActiveTrip m_active/)
    assert.match(read("client/IActiveTrip.h"), /class IActiveTrip/)
    assert.match(gate, /m_active\.pickLastOpen/)
    assert.match(gate, /m_active\.select/)
    assert.match(read("client/IActiveTrip.cpp"), /lastTripId\(\)/)
    assert.match(read("client/IActiveTrip.cpp"), /setLastTripId/)
    assert.match(read("client/IActiveTrip.cpp"), /Qt::ISODate/)
    assert.doesNotMatch(gate, /->lastTripId\(/)
    assert.doesNotMatch(gate, /setLastTripId/)
    assert.doesNotMatch(gate, /toString\(Qt::ISODate\)/)
    const cmake = read("client/CMakeLists.txt")
    assert.match(cmake, /AboutViewModel\.cpp/)
    assert.match(cmake, /IActiveTrip\.cpp/)
  })

  it("writes segment fields from SegmentEditor and keeps fresh view models", () => {
    const plan = read("client/PlanViewModel.cpp")
    const editor = read("client/SegmentEditor.cpp")
    assert.match(plan, /SegmentEditor::add/)
    assert.match(plan, /SegmentEditor::isKnownKind/)
    assert.doesNotMatch(plan, /newRecordId/)
    assert.match(editor, /newRecordId/)
    assert.match(editor, /operatorName/)
    assert.match(editor, /saveSegment/)
    assert.doesNotMatch(editor, /isLandDay/)
    assert.match(read("client/ui/Formats.cpp"), /bool isLandDay/)
    assert.doesNotMatch(read("client/FrameViewModel.cpp"), /SegmentCatalogEntry/)
    assert.doesNotMatch(read("client/FrameViewModel.cpp"), /SegmentEditor/)
    assert.match(read("client/CMakeLists.txt"), /SegmentEditor\.cpp/)
    assert.match(read("features/today/TodayViewModel.cpp"), /qmlFreshInstance<TodayViewModel>/)
    assert.match(read("features/leave-by/LeaveByViewModel.cpp"), /qmlFreshInstance<LeaveByViewModel>/)
    const verify = read("tools/verify.ps1")
    assert.match(
      verify,
      /skin_view_models\.test\.js",\r?\n\s+"host\/tests\/schema\/skin_plan_frame\.test\.js"/
    )
  })
})
