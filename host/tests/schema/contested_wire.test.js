/**
 * Ticket 47. The contested sheet is a bound component, the pull route
 * hands open conflicts to the client through mayPull, and the app wires
 * that answer to the sheet. Clients still do not push conflicts.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const read = (rel) => readFileSync(join(root, rel), "utf8")

describe("contested sheet wire", () => {
  it("gives both repeater delegates a required property and leaves Popup.contentHeight alone", () => {
    const qml = read("client/qml/conflict/ContestedFieldSheet.qml")
    assert.match(qml, /pragma ComponentBehavior: Bound/)
    assert.equal(
      (qml.match(/required property (?:string|var) modelData/g) || []).length,
      2
    )
    assert.doesNotMatch(qml, /property\s+\w+\s+contentHeight\b/)
    assert.match(qml, /property int bodyHeight:/)
    assert.match(qml, /Math\.min\(520, bodyHeight\)/)
  })

  it("pulls open conflicts through mayPull and still refuses a conflicts push", () => {
    const pull = read("host/pb_hooks/routes/sync_pull_route_lib.js")
    assert.match(pull, /mayPull\("conflicts"/)
    assert.match(pull, /pullOpenConflicts/)
    assert.match(pull, /resolution/)
    const push = read("host/pb_hooks/routes/sync_push_route_lib.js")
    assert.match(push, /if \(!syncLib\.isPushable\(collection\)\)/)
    const pack = read("host/pb_hooks/synced_collections_pack.js")
    const syncs = pack.split('"not_yet"')[0]
    const held = pack.split('"not_yet"')[1]
    assert.ok(held, "the pack has a not_yet list")
    assert.match(held, /"name": "conflicts"/)
    assert.doesNotMatch(syncs, /"name": "conflicts"/)
  })

  it("installs the sheet on the write queue and feeds it from the pull hook", () => {
    const app = read("app/AppServices.cpp")
    assert.match(app, /new ContestedSheetModel\(&app\)/)
    assert.match(app, /WriteQueue/)
    assert.match(app, /ContestedSheetModel::install\(contestedSheet\)/)
    const wiring = read("host/SyncWiring.cpp")
    assert.match(wiring, /setWriteQueue\(&writes\)/)
    assert.match(wiring, /m_pull->setPulledHook\(/)
    assert.match(wiring, /takePull\(/)
    const session = read("host/ServerSession.cpp")
    assert.match(session, /ContestedSheetModel::proposalQueued/)
    assert.match(session, /m_push->flush\(\)/)
    const model = read("client/conflict/ContestedSheetModel.cpp")
    assert.match(model, /emit proposalQueued\(m_collection\)/)
  })

  it("loads the sheet from AppFrame through a lazy Loader and adds no quoted UI words", () => {
    const frame = read("app/qml/AppFrame.qml")
    assert.match(frame, /Loader/)
    assert.match(frame, /active: Contested\.hasContest/)
    assert.match(
      frame,
      /qrc:\/qt\/qml\/TripPlanner\/Overlays\/qml\/conflict\/ContestedFieldSheet\.qml/
    )
    assert.doesNotMatch(frame, /text:\s*"/)
    assert.doesNotMatch(frame, /qsTr\(/)
  })
})
