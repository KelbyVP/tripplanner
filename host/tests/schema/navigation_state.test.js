/**
 * Ticket 46. The shell tab, overlay stack, sheet, and back() live on
 * NavigationState. MemoryDetail sits with the Memories screen.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { existsSync, readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const read = (rel) => readFileSync(join(root, rel), "utf8")

describe("navigation state", () => {
  it("owns the tab, the overlay stack, the sheet, and back()", () => {
    const header = read("client/ui/NavigationState.h")
    const cpp = read("client/ui/NavigationState.cpp")
    assert.match(header, /class NavigationState/)
    assert.match(header, /QML_NAMED_ELEMENT\(NavigationState\)/)
    assert.match(header, /QML_SINGLETON/)
    assert.match(header, /QString tab\(/)
    assert.match(header, /QStringList stack\(/)
    assert.match(header, /QString sheet\(/)
    assert.match(header, /void back\(/)
    assert.match(cpp, /NavigationState::back\(/)
    assert.match(cpp, /m_sheet/)
    assert.match(cpp, /DestinationCatalogue::tabUnder/)
    assert.match(cpp, /qmlSingleton<NavigationState>/)
    const skin = read("client/CMakeLists.txt")
    const skinStart = skin.indexOf("qt_add_library(TripPlannerSkin STATIC")
    const skinEnd = skin.indexOf("tp_forbid_network(TripPlannerSkin)")
    assert.ok(skinStart >= 0 && skinEnd > skinStart)
    assert.match(skin.slice(skinStart, skinEnd), /ui\/NavigationState\.cpp/)
  })

  it("makes AppFrame read and write NavigationState", () => {
    const frame = read("app/qml/AppFrame.qml")
    assert.match(frame, /NavigationState\.seed\(initialPage\)/)
    assert.match(frame, /readonly property string destination: NavigationState\.tab/)
    assert.match(frame, /readonly property bool leaveByOpen: NavigationState\.leaveByOpen/)
    assert.match(frame, /readonly property bool captureOpen: NavigationState\.captureOpen/)
    assert.match(frame, /readonly property bool screeningOpen: NavigationState\.screeningOpen/)
    assert.match(frame, /readonly property bool readinessOpen: NavigationState\.readinessOpen/)
    assert.match(frame, /readonly property bool inTownOpen: NavigationState\.inTownOpen/)
    assert.match(frame, /readonly property bool settingsOpen: NavigationState\.settingsOpen/)
    assert.match(frame, /readonly property string screeningDay: NavigationState\.screeningDay/)
    assert.match(frame, /NavigationState\.presentTab\(/)
    assert.match(frame, /NavigationState\.openOverlay\(/)
    assert.match(frame, /NavigationState\.back\(/)
    assert.match(frame, /NavigationState\.setTab\(/)
    assert.match(frame, /NavigationState\.setScreeningDay\(/)
    assert.doesNotMatch(frame, /leaveByOpen =/)
    assert.doesNotMatch(frame, /destination =/)
    assert.match(read("client/qml/PortsTab.qml"), /selectTab\("today"\)/)
    assert.doesNotMatch(read("client/qml/PortsTab.qml"), /destination =/)
  })

  it("moves MemoryDetail next to the Memories screen", () => {
    const detail = "client/qml/MemoryDetail.qml"
    assert.equal(existsSync(join(root, detail)), true)
    assert.equal(existsSync(join(root, "app/qml/components/MemoryDetail.qml")), false)
    assert.match(read(detail), /import QtMultimedia/)
    const client = read("client/CMakeLists.txt")
    const ui = client.slice(client.indexOf("qt_add_library(TripPlannerMemoriesUi STATIC"))
    const uiLink = ui.slice(0, ui.indexOf("qt_add_qml_module(TripPlannerMemoriesUi"))
    assert.match(uiLink, /target_link_libraries\(TripPlannerMemoriesUi/)
    assert.doesNotMatch(uiLink, /Qt6::Multimedia/)
    assert.match(ui, /qml\/MemoryDetail\.qml/)
    const iface = client.slice(client.indexOf("add_library(TripPlannerClient INTERFACE"))
    const ifaceLink = iface.slice(0, iface.indexOf("tp_forbid_network(TripPlannerClient)"))
    assert.doesNotMatch(ifaceLink, /Qt6::Multimedia/)
    const app = read("app/CMakeLists.txt")
    const overlay = app.slice(app.indexOf("qt_add_library(TripPlannerMemoryOverlays STATIC"))
    const overlayBlock = overlay.slice(0, overlay.indexOf("qt_add_executable"))
    assert.match(overlayBlock, /Qt6::Multimedia/)
    assert.doesNotMatch(overlayBlock, /MemoryDetail\.qml/)
    const gate = read("tools/verify-ui.ps1") + read("tools/gates/ui-static.ps1")
    assert.match(gate, /client\/qml\/MemoryDetail\.qml/)
    assert.doesNotMatch(gate, /app\/qml\/components\/MemoryDetail\.qml/)
    assert.match(read("client/tests/tst_memories_review.cpp"), /client\/qml\/MemoryDetail\.qml/)
    assert.doesNotMatch(read("client/tests/tst_memories_review.cpp"), /app\/qml\/components\/MemoryDetail\.qml/)
    assert.match(read("app/tests/qml/tst_memory_detail.qml"), /import TripPlanner\.MemoriesUi/)
    assert.doesNotMatch(read("app/tests/qml/tst_memory_detail.qml"), /import TripPlanner\.MemoryOverlays/)
    const budget = read("client/tools/word_budget_check.py")
    assert.match(budget, /_client_qml\.glob\("\*\.qml"\)/)
  })
})
