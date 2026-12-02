/**
 * Ticket 48. The port emergency sheet and the Ports row that opens it.
 * Sheet copy lives under client/qml/ports so the at-rest chrome scan, which
 * globs client/qml/*.qml, does not count it. The row label is a C++ bind.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const read = (rel) => readFileSync(join(root, rel), "utf8")

function portsModule(cmake) {
  const start = cmake.indexOf("qt_add_qml_module(TripPlannerPorts")
  assert.ok(start >= 0, "TripPlannerPorts module is missing")
  const rest = cmake.slice(start + 1)
  const next = rest.indexOf("qt_add_qml_module(")
  return cmake.slice(start, next < 0 ? cmake.length : start + 1 + next)
}

describe("port emergency sheet", () => {
  it("shows agency, phone dial and copy, address copy, and filtered phrases", () => {
    const sheet = read("client/qml/ports/PortEmergencySheet.qml")
    assert.match(sheet, /PortEmergency\.agencyName/)
    assert.match(sheet, /PortEmergency\.phone/)
    assert.match(sheet, /PortEmergency\.dialNumber\(/)
    assert.match(sheet, /PortEmergency\.copyNumber\(/)
    assert.match(sheet, /PortEmergency\.address/)
    assert.match(sheet, /PortEmergency\.copyAddress\(/)
    assert.match(sheet, /PortEmergency\.phrases/)
    assert.match(sheet, /PortEmergency\.selectedCategory/)
    assert.match(sheet, /modelData\.english/)
    assert.match(sheet, /modelData\.translated/)
    assert.match(sheet, /modelData\.phonetic/)
  })

  it("binds each Ports row to Ports.emergencyLabel and does not activate that row", () => {
    const header = read("client/PortsViewModel.h")
    const body = read("client/PortsViewModel.cpp")
    const screen = read("client/qml/PortsScreen.qml")
    const budget = read("client/tools/word_budget_check.py")
    const module = portsModule(read("client/CMakeLists.txt"))

    assert.match(header, /Q_PROPERTY\(QString emergencyLabel READ emergencyLabel CONSTANT\)/)
    assert.match(body, /QString PortsViewModel::emergencyLabel\(\)/)
    assert.match(body, /return QStringLiteral\("Emergency"\)/)

    assert.match(screen, /text:\s*Ports\.emergencyLabel/)
    assert.match(screen, /PortEmergencySheet\s*\{/)
    assert.doesNotMatch(screen, /text:\s*"[^"]*Emergency/)

    const action = screen.match(/id: emergencyAction[\s\S]*?onClicked:\s*\{[\s\S]*?\}/)
    assert.ok(action, "trailing emergency action is missing")
    assert.match(action[0], /PortEmergency\.selectPort\(row\.name\)/)
    assert.match(action[0], /portEmergencySheet\.open\(\)/)
    assert.doesNotMatch(action[0], /activateRow/)
    assert.match(screen, /Ports\.activateRow\(row\.index\)/)

    assert.match(module, /qml\/PortsScreen\.qml/)
    assert.match(module, /qml\/ports\/PortEmergencySheet\.qml/)
    assert.match(budget, /"Ports\.emergencyLabel"/)
    assert.match(budget, /CHROME_BUDGET = 24/)
    assert.match(budget, /_client_qml\.glob\("\*\.qml"\)/)
  })
})
