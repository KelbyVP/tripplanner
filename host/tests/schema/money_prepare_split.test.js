/**
 * Ticket 45. Money and Prepare format their lines in C++. In Town interview
 * and shortlist are their own types, and the card deadline fit lives in kit.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const read = (rel) => readFileSync(join(root, rel), "utf8")

describe("money, prepare, and in-town splits", () => {
  it("formats tip, exchange, and envelope lines on the money view model", () => {
    const header = read("client/money/MoneyViewModel.h")
    const cpp = read("client/money/MoneyViewModel.cpp")
    for (const name of ["tipLine", "totalLine", "convertedLine", "rateSummaryLine"]) {
      assert.match(header, new RegExp("QString " + name))
    }
    assert.match(cpp, /Tip: /)
    assert.match(cpp, /Total: /)
    assert.match(cpp, /Rate: 1 USD/)
    assert.match(cpp, /Markets: /)

    const tip = read("client/qml/money/TipCalculatorCard.qml")
    assert.match(tip, /Money\.tipLine/)
    assert.match(tip, /Money\.totalLine/)
    assert.doesNotMatch(tip, /suggestedTip/)
    assert.doesNotMatch(tip, /toFixed/)

    const exchange = read("client/qml/money/ExchangeRateCard.qml")
    assert.match(exchange, /Money\.convertedLine/)
    assert.match(exchange, /Money\.rateSummaryLine/)
    assert.doesNotMatch(exchange, /0\.91/)
    assert.doesNotMatch(exchange, /CurrencyConverter\.convert/)

    const cash = read("client/qml/money/CashEnvelopeCard.qml")
    assert.match(cash, /guidanceRows/)
    assert.doesNotMatch(cash, /Markets:/)
  })

  it("moves luggage and climate lines onto Prepare and splits the screen", () => {
    const header = read("client/prepare/PrepareViewModel.h")
    assert.match(header, /checkedWeightLine/)
    assert.match(header, /luggageRatio/)
    assert.match(header, /climateBadgeText/)

    const screen = read("client/qml/prepare/PrepareScreen.qml")
    assert.match(screen, /RequirementList/)
    assert.match(screen, /LuggagePanel/)
    assert.match(screen, /WhySheet/)
    assert.doesNotMatch(screen, /ClimateAdvisory/)
    assert.doesNotMatch(screen, /toFixed/)

    const luggage = read("client/qml/prepare/LuggagePanel.qml")
    assert.match(luggage, /Prepare\.checkedWeightLine/)
    assert.match(luggage, /Prepare\.luggageRatio/)
    assert.doesNotMatch(luggage, /toFixed/)
    assert.doesNotMatch(luggage, /0\.9/)

    const cmake = read("client/CMakeLists.txt")
    assert.match(cmake, /qml\/prepare\/RequirementList\.qml/)
    assert.match(cmake, /qml\/prepare\/LuggagePanel\.qml/)
    assert.match(cmake, /qml\/prepare\/WhySheet\.qml/)
    const prepareLib = cmake.slice(
      cmake.indexOf("qt_add_library(TripPlannerPrepare"),
      cmake.indexOf("qt_add_library(TripPlannerPack")
    )
    assert.match(prepareLib, /prepare\/LuggageBalanceCalculator\.cpp/)
    assert.match(prepareLib, /prepare\/PortClimateAdvisoryService\.cpp/)
    const packLib = cmake.slice(
      cmake.indexOf("qt_add_library(TripPlannerPack"),
      cmake.indexOf("qt_add_library(TripPlannerMemories")
    )
    assert.doesNotMatch(packLib, /LuggageBalanceCalculator\.cpp/)
    assert.doesNotMatch(packLib, /PortClimateAdvisoryService\.cpp/)
  })

  it("splits the in-town interview and shortlist and calls the kit fit", () => {
    read("client/intown/InTownInterviewVM.h")
    read("client/intown/InTownShortlistVM.h")
    const parent = read("client/intown/InTownViewModel.cpp")
    assert.match(parent, /m_interview\./)
    assert.match(parent, /m_shortlist\./)
    assert.doesNotMatch(parent, /durationMin \* 1\.2/)

    const fit = read("kit/InTownFit.cpp")
    assert.match(fit, /inTownCardFits/)
    assert.match(fit, /durationMin \* 1\.2/)
    assert.match(read("client/intown/InTownShortlistVM.cpp"), /inTownCardFits/)

    const cmake = read("client/CMakeLists.txt")
    assert.match(cmake, /intown\/InTownInterviewVM\.cpp/)
    assert.match(cmake, /intown\/InTownShortlistVM\.cpp/)
  })
})
