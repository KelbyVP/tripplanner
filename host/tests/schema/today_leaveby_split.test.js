/**
 * Ticket 43. Today talks to a day-artwork coordinator, a diary, and the
 * active day. Leave-by inputs, the group list, and the snapshot service sit
 * outside LeaveByViewModel. create() stays a fresh QML instance.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const read = (rel) => readFileSync(join(root, rel), "utf8")

describe("today and leave-by split", () => {
  it("moves channel calls and the poll timer onto the coordinator", () => {
    const today = read("features/today/TodayViewModel.cpp")
    const header = read("features/today/TodayViewModel.h")
    const coordinator = read("host/DayArtworkCoordinator.cpp")
    const coordHeader = read("host/DayArtworkCoordinator.h")
    for (const include of ["AssetChannel.h", "ArtworkEnsure.h", "ArtworkPipelineLog.h"]) {
      assert.doesNotMatch(today, new RegExp(`#include "${include}"`))
      assert.match(coordinator, new RegExp(`#include "${include}"`))
    }
    assert.match(read("host/IDayArtwork.h"), /class IDayArtwork/)
    assert.match(coordHeader, /public IDayArtwork/)
    assert.match(coordHeader, /using TodayArtworkController = DayArtworkCoordinator/)
    assert.match(coordHeader, /QTimer m_pollTimer/)
    assert.doesNotMatch(header, /QTimer m_/)
    assert.match(coordinator, /ensurePostcard\(/)
    assert.match(coordinator, /ensureHeroCaption\(/)
    assert.match(coordinator, /m_pollTimer/)
    assert.match(today, /m_artwork\./)
    assert.match(today, /onPollTimeout/)
    const host = read("host/CMakeLists.txt")
    const sources = host.slice(0, host.indexOf("qt_add_library(TripPlannerHost"))
    assert.match(sources, /AssetChannel\.cpp/)
    assert.match(sources, /DayArtworkCoordinator\.cpp/)
  })

  it("resolves both cache-url branches through one function", () => {
    const body = read("host/HeroSourceResolver.cpp")
    const usable = body.slice(body.indexOf("QString usableCacheFileUrl"))
    assert.equal([...usable.matchAll(/return resolve\(path\)/g)].length, 2)
    assert.doesNotMatch(usable, /fromLocalFile/)
    assert.match(body, /QUrl::fromLocalFile/)
    assert.match(read("features/today/TodayViewModel.cpp"), /HeroSourceResolver::usableCacheFileUrl/)
  })

  it("paints the diary through DiaryVM and selects the day through IActiveDay", () => {
    const today = read("features/today/TodayViewModel.cpp")
    assert.match(today, /m_diary\.paint\(/)
    assert.doesNotMatch(today, /forDate\(/)
    assert.doesNotMatch(today, /saveEvent\(/)
    assert.doesNotMatch(today, /LastDateStore::/)
    assert.match(read("features/today/DiaryVM.cpp"), /forDate\(/)
    assert.match(read("features/today/DiaryVM.cpp"), /saveEvent\(/)
    assert.match(read("features/today/DiaryVM.h"), /DayEventStore/)
    assert.match(read("features/today/IActiveDay.h"), /class IActiveDay/)
    assert.match(read("features/today/ActiveDay.h"), /public IActiveDay/)
    assert.match(today, /m_active\.selectPrevDay\(/)
    assert.match(today, /m_active\.selectDate\(/)
    assert.match(today, /m_active\.restoreLastDate\(/)
    assert.match(read("features/today/ActiveDay.cpp"), /LastDateStore::save/)
    assert.match(read("features/today/ActiveDay.cpp"), /LastDateStore::load/)
  })

  it("moves HeroResolve into the today feature and leaves the stores in client", () => {
    const client = read("client/CMakeLists.txt")
    const today = read("features/today/CMakeLists.txt")
    assert.match(today, /HeroResolve\.cpp/)
    assert.doesNotMatch(client, /HeroResolve\.cpp/)
    assert.match(client, /DayEventStore\.cpp/)
    assert.match(client, /LastDateStore\.cpp/)
    assert.match(client, /LeaveByNotifier\.cpp/)
    assert.match(read("client/tests/CMakeLists.txt"), /features\/today\/HeroResolve\.cpp/)
    assert.match(read("features/today/TodayViewModel.cpp"), /#include "HeroResolve.h"/)
  })

  it("keeps both creates as fresh QML instances", () => {
    const today = read("features/today/TodayViewModel.cpp")
    const leave = read("features/leave-by/LeaveByViewModel.cpp")
    assert.match(today, /qmlFreshInstance<TodayViewModel>/)
    assert.match(leave, /qmlFreshInstance<LeaveByViewModel>/)
    assert.doesNotMatch(today, /qmlSingleton</)
    assert.doesNotMatch(leave, /qmlSingleton</)
    assert.doesNotMatch(today, /static TodayViewModel/)
    assert.doesNotMatch(leave, /static LeaveByViewModel/)
  })

  it("keeps the snapshot split and moves inputs, group, and service out", () => {
    const types = read("kit/LeaveByTypes.h")
    assert.match(types, /struct LeaveBySnapshot : LeaveByResult, LeaveByCopy, LeaveByNotifierState/)
    assert.match(types, /struct LeaveByInputs/)
    const leaveCmake = read("features/leave-by/CMakeLists.txt")
    const client = read("client/CMakeLists.txt")
    assert.match(client, /features\/leave-by\/LeaveByCache\.cpp/)
    assert.doesNotMatch(client, /client\/LeaveByCache\.cpp/)
    assert.match(leaveCmake, /LeaveByInputs\.cpp/)
    assert.match(leaveCmake, /LeaveByService\.cpp/)
    assert.match(leaveCmake, /LeaveByGroupVM\.cpp/)
    const leave = read("features/leave-by/LeaveByViewModel.cpp")
    assert.match(leave, /LeaveByService::compute/)
    assert.match(leave, /m_group\.refresh/)
    assert.doesNotMatch(leave, /in\.dayKind/)
    assert.doesNotMatch(leave, /GroupLine::compose/)
    assert.match(read("features/leave-by/LeaveByInputs.cpp"), /in\.dayKind/)
    assert.match(read("features/leave-by/LeaveByService.cpp"), /leaveByInputsFor/)
    assert.match(read("features/leave-by/LeaveByGroupVM.cpp"), /GroupLine::compose/)
    assert.match(read("features/leave-by/LeaveByViewModel.h"), /LeaveByCache m_cache/)
  })
})
