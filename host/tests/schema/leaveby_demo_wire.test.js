/**
 * Ticket 50. Leave-by's live distance line, the capture-ledger import,
 * and the launch/settings demo levers.
 *
 * clearDemo stays C++ only. TripPlannerClient does not link Leave-by.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync, readdirSync, statSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const read = (rel) => readFileSync(join(root, rel), "utf8")

function cppFiles(dir, out) {
  for (const entry of readdirSync(dir)) {
    const full = join(dir, entry)
    if (statSync(full).isDirectory()) {
      if (entry === "tests") continue
      cppFiles(full, out)
      continue
    }
    if (entry.endsWith(".cpp")) out.push(full)
  }
}

describe("leave-by demo wire", () => {
  it("keeps clearDemo off the QML metaobject", () => {
    const header = read("features/leave-by/LeaveByViewModel.h")
    const lines = header.split("\n")
    const index = lines.findIndex((line) => /\bclearDemo\s*\(/.test(line))
    assert.ok(index > 0, "clearDemo is declared")
    assert.doesNotMatch(lines[index], /Q_INVOKABLE/)
    assert.doesNotMatch(lines[index - 1], /Q_INVOKABLE/)
    assert.match(read("features/leave-by/LeaveByViewModel.cpp"), /void LeaveByViewModel::clearDemo\(/)
    const test = read("features/leave-by/tests/tst_leave_by_view_model.cpp")
    assert.match(test, /void TstLeaveByViewModel::demoAndClockApiAreNotQml/)
    assert.match(test, /indexOfMethod\("clearDemo\(\)"\)/)
  })

  it("uses RouteMetrics coordinate math only when a fix and a port coordinate exist", () => {
    const vm = read("features/leave-by/LeaveByViewModel.cpp")
    assert.match(vm, /QString LeaveByViewModel::liveDistanceComparison\(/)
    assert.match(vm, /AppMode::lookLock\(\)/)
    assert.match(vm, /PortPack::coordFor/)
    assert.match(vm, /kit\/data\/port_coordinates\/packs\/2026\.09\.1\.json/)
    assert.match(vm, /RouteMetricsService::haversineDistance/)
    assert.match(vm, /RouteMetricsService::estimateWalkDuration/)
    assert.match(vm, /RouteMetricsService::estimateTaxiDuration/)
    assert.match(vm, /RouteMetricsService::formatTravelComparison/)
    assert.match(vm, /QString LeaveByViewModel::locationMeta\(/)
    assert.match(vm, /liveDistanceComparison\(\)/)
    assert.doesNotMatch(vm, /RouteMetricsService::loadManifest/)
    assert.doesNotMatch(vm, /\.loadManifest\(/)
    assert.doesNotMatch(vm, /walk_manifest/)

    const engine = read("features/leave-by/LeaveByEngine.cpp")
    assert.match(engine, /out\.locationMeta = QStringLiteral\("%1 min walk/)
    assert.match(engine, /out\.travelMeta = QStringLiteral\("%1 min %2 \+ buffer"\)/)
    assert.doesNotMatch(engine, /RouteMetricsService/)

    assert.match(
      read("client/PortPack.cpp"),
      /kit\/data\/port_coordinates\/packs\/2026\.09\.1\.json/
    )
    assert.match(read("features/leave-by/LeaveByWalkPack.cpp"), /LeaveByWalkPack::shipped\(/)
    assert.match(read("features/leave-by/LeaveByWalkPack.cpp"), /walk_manifest\.json/)
    assert.doesNotMatch(read("features/leave-by/RouteMetricsService.cpp"), /walk_manifest/)

    const leaveByDir = join(root, "features/leave-by")
    const sources = []
    cppFiles(leaveByDir, sources)
    const readers = sources.filter((file) =>
      readFileSync(file, "utf8").includes("walk_manifest.json")
    )
    assert.deepEqual(
      readers.map((file) => file.slice(root.length + 1).split("\\").join("/")),
      ["features/leave-by/LeaveByWalkPack.cpp"]
    )
  })

  it("imports a present capture index and stays quiet when the file is missing", () => {
    const ctrl = read("client/capture/CaptureController.cpp")
    assert.match(ctrl, /importCaptureIndex\(/)
    assert.match(ctrl, /kvp::ErrorCode::FileMissing/)
    assert.match(ctrl, /qWarning\(/)
    const call = ctrl.slice(ctrl.indexOf("importCaptureIndex("))
    const warning = call.indexOf("qWarning(")
    const missing = call.indexOf("FileMissing")
    assert.ok(missing > 0 && warning > missing, "FileMissing is handled before qWarning")
  })

  it("applies launch demo flags and a client-side settings hook", () => {
    const launch = read("app/LaunchOptions.h")
    assert.match(launch, /--demo-state/)
    assert.match(launch, /--demo-offset/)
    assert.match(launch, /"ok"/)
    assert.match(launch, /"warn"/)
    assert.match(launch, /"alert"/)

    const app = read("app/AppServices.cpp")
    assert.match(app, /LeaveByViewModel::setProductionLocation/)
    assert.match(app, /LeaveByViewModel::armDemoState/)
    assert.match(app, /LeaveByViewModel::armDemoOffset/)
    assert.match(app, /SettingsModel::setLeaveByDemoHook/)
    assert.match(app, /LeaveByViewModel::onSettingsDemoPreview/)

    const settingsH = read("client/SettingsModel.h")
    const settingsC = read("client/SettingsModel.cpp")
    assert.match(settingsH, /setLeaveByDemoHook/)
    assert.match(settingsH, /previewLeaveByDemo/)
    assert.doesNotMatch(settingsH, /LeaveByViewModel/)
    assert.doesNotMatch(settingsC, /LeaveByViewModel/)
    assert.match(settingsC, /hook\(state\)/)

    const client = read("client/CMakeLists.txt")
    assert.doesNotMatch(client, /TripPlannerLeaveBy/)
    assert.match(read("app/CMakeLists.txt"), /TripPlannerLeaveBy/)
    assert.match(read("features/leave-by/CMakeLists.txt"), /TripPlannerClient/)
  })
})
