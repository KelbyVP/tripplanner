/**
 * Ticket 49. Occasion categories are a priority table, and the next
 * occasion is a parsed ship clock. Today paints those choices.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const read = (rel) => readFileSync(join(root, rel), "utf8")

describe("occasion filter wire", () => {
  it("parses the next occasion and categorizes from a priority table", () => {
    const cpp = read("features/today/OccasionFilterService.cpp")
    assert.match(cpp, /TimeDomain::parseShipHhmm/)
    assert.doesNotMatch(cpp, />\s*currentHhmm/)
    assert.match(cpp, /kCategoryRules/)
    assert.match(cpp, /kind\.contains\(token\)/)
    assert.doesNotMatch(cpp, /kind\.contains\(QLatin1String/)
    assert.match(cpp, /categoryChoices/)
    assert.match(read("features/today/OccasionFilterService.h"), /categoryChoices/)
    assert.match(read("features/today/tests/tst_occasion_filter.cpp"), /9:30/)
    assert.match(read("kit/TimeDomain.h"), /parseShipHhmm/)
  })

  it("exposes the choices from the diary paint path", () => {
    const vm = read("features/today/TodayViewModel.cpp")
    const header = read("features/today/TodayViewModel.h")
    const start = vm.indexOf("void TodayViewModel::paintDiary()")
    const end = vm.indexOf("void TodayViewModel::notifyAll()")
    assert.ok(start >= 0 && end > start)
    const body = vm.slice(start, end)
    assert.match(body, /OccasionFilterService::categoryChoices/)
    assert.match(body, /m_activeCategory/)
    assert.match(body, /m_categoryChoices/)
    assert.match(header, /activeCategory/)
    assert.match(header, /categoryChoices/)
    assert.match(header, /bool lookLock/)
    assert.match(vm, /adv\.deltaMinutes == 0 \|\| AppMode::lookLock\(\)/)
    assert.doesNotMatch(vm, /!adv\.message\.isEmpty\(\)/)
    assert.doesNotMatch(vm, /!message\.isEmpty\(\)/)
    const leaveBy = read("features/leave-by/LeaveByViewModel.cpp")
    assert.match(leaveBy, /adv\.deltaMinutes == 0 \|\| AppMode::lookLock\(\)/)
    assert.doesNotMatch(leaveBy, /!adv\.message\.isEmpty\(\)/)
  })

  it("paints filter chips and hides them under look-lock or one category", () => {
    const qml = read("features/today/qml/TodayScreen.qml")
    assert.match(qml, /Repeater/)
    assert.match(qml, /model:\s*Today\.categoryChoices/)
    assert.match(qml, /text:\s*Today\.categoryChoices\[/)
    assert.match(qml, /label:\s*Today\.activeCategory/)
    assert.match(
      qml,
      /visible:\s*!Today\.lookLock && Today\.categoryChoices\.length > 1/
    )
    const budget = read("client/tools/word_budget_check.py")
    assert.match(budget, /"Today\.activeCategory"/)
    assert.match(budget, /"Today\.categoryChoices"/)
    assert.match(budget, /CHROME_BUDGET = 24/)
    const verify = read("tools/verify.ps1")
    const skin = verify.indexOf('"host/tests/schema/skin_view_models.test.js"')
    const pin = verify.indexOf('"host/tests/schema/occasion_filter_wire.test.js"')
    const next = verify.indexOf('"host/tests/schema/rule_exports_called.test.js"')
    assert.ok(skin >= 0 && pin > skin && next > pin)
  })
})
