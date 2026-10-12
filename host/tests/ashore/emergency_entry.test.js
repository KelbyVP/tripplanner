/**
 * Brief 23 PR 3 - the ashore emergency entry points, pinned as source text.
 *
 * WHY THIS EXISTS
 * ---------------
 * The QML harness carries no trip repository, so the Ports list has no rows:
 * the row-level rule - a trailing 56 dp emergency affordance that opens the
 * sheet for that port and never activates the row (Brief 16 K15 stays true) -
 * cannot be flipped from a rendered tree. Today's chip can be tapped for real
 * in features/today/tests/qml, because the fixture's live day is a port day.
 * This file pins the rest: the geometry, the z order, the bind-only words,
 * and the registration that keeps the chrome budget honest. Sources are read
 * as text for the reason client_collection_targets.test.js gives: running a
 * C++ binary from a node test would make this gate depend on a configured Qt
 * kit that tools/verify.ps1 deliberately does not have.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const read = (p) => readFileSync(join(root, p), "utf8")

describe("brief 23 pr 3 emergency entry points", () => {
  const ports = read("client/qml/PortsScreen.qml")
  const today = read("features/today/qml/TodayScreen.qml")
  const todayVm = read("features/today/TodayViewModel.h")
  const todayCmake = read("features/today/CMakeLists.txt")
  const budget = read("client/tools/word_budget_check.py")

  it("a ports row reserves the trailing 56 dp from the row tap", () => {
    // Brief 23 K3: the row cue narrows so the trailing 56 dp stays the
    // emergency hit box. Exactly one row-activation call remains in the
    // file, the row cue's own - a second one would let the button walk the
    // traveler to Today out from under the sheet.
    assert.match(ports, /anchors\.rightMargin: 56\b/)
    assert.equal(ports.match(/activateRow/g).length, 1)
  })

  it("the ports emergency button sits at z 2 and opens the sheet for its port", () => {
    assert.match(ports, /objectName: "portsEmergencyButton"/)
    assert.match(ports, /\n\s*z: 2\b/)
    assert.match(ports, /EmergencyPort\.selectPort\(row\.name\)/)
    assert.match(ports, /portEmergencySheet\.open\(\)/)
    assert.match(ports, /PortEmergencySheet\s*\{/)
  })

  it("the ashore chip binds land days and opens the sheet for Today's port", () => {
    // Brief 23 K4: sea days suppress the control, and the sheet is
    // pre-targeted to the day's port call.
    assert.match(today, /objectName: "ashoreChip"/)
    assert.match(today, /visible: Today\.isLandDay/)
    assert.match(today, /EmergencyPort\.selectPort\(Today\.portName\)/)
    assert.match(today, /todayEmergencySheet\.open\(\)/)
    assert.match(today, /PortEmergencySheet\s*\{/)
  })

  it("the chip label is a view-model bind, never a QML literal", () => {
    assert.match(todayVm, /portInfoLabel/)
    assert.match(today, /text: Today\.portInfoLabel/)
    // Neither screen paints standing words. The tooltip bodies are qsTr
    // calls and every other painted string is a bind, so a bare text
    // literal in either file is a chrome-budget regression.
    assert.doesNotMatch(today, /\btext:\s*"/)
    assert.doesNotMatch(ports, /\btext:\s*"/)
  })

  it("the new bind is registered and the chrome budget is untouched", () => {
    assert.match(budget, /"Today\.portInfoLabel"/)
    assert.match(budget, /CHROME_BUDGET = 24\b/)
  })

  it("the Today module declares the Ports dependency the sheet import needs", () => {
    assert.match(todayCmake, /DEPENDENCIES[\s\S]*?TripPlanner\.Ports/)
  })
})
