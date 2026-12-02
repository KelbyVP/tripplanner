/**
 * Ticket 40. The composition root is one install hook and one session graph.
 * Per-screen create hooks and the file-scope session pointers are gone.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const read = (rel) => readFileSync(join(root, rel), "utf8")

describe("composition root", () => {
  it("arms one install hook and keeps screening off ISessionAware", () => {
    const app = read("app/AppServices.cpp")
    const attach = read("app/SessionAttach.cpp")
    assert.match(app, /SessionInstall::arm\(&ServerSession::attachInstalled\)/)
    assert.doesNotMatch(app, /setCreateAttach/)
    assert.match(attach, /struct SessionGraph/)
    assert.doesNotMatch(attach, /QPointer<LeaveByViewModel> g_leaveBy/)
    assert.match(read("client/ui/ISessionAware.h"), /attachSession\(ServerSession \*session\)/)
    assert.match(attach, /is_base_of_v<ISessionAware, ScreeningViewModel>/)
    assert.doesNotMatch(read("features/today/TodayViewModel.cpp"), /static DayEventStore/)
    assert.match(app, /make_unique<OnnxScreenBackend>/)
    assert.match(app, /make_unique<QtScreenMedia>/)
    assert.doesNotMatch(app, /static OnnxScreenBackend/)
    assert.doesNotMatch(app, /static QtScreenMedia/)
  })

  it("names the identity policy, the sync wiring, and the folder dialog", () => {
    const session = read("host/ServerSession.cpp")
    assert.match(session, /ChannelIdentityPolicy::applyShared/)
    assert.match(session, /ChannelIdentityPolicy::applySeparate/)
    assert.match(session, /SyncWiring::bind/)
    assert.match(read("host/CMakeLists.txt"), /ChannelIdentityPolicy\.cpp/)
    assert.match(read("host/CMakeLists.txt"), /SyncWiring\.cpp/)
    assert.match(read("client/CMakeLists.txt"), /platform\/WinFolderDialog\.cpp/)
    assert.match(read("app/AppServices.cpp"), /nativeWinFolderPick/)
    assert.doesNotMatch(read("app/AppServices.cpp"), /CoCreateInstance/)
  })
})
