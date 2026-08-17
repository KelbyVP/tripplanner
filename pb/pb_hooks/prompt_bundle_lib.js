/// <reference path="../pb_data/types.d.ts" />
/**
 * Prompt pipeline orchestrator (Brief 04 cleanup).
 * Owns concat order only — does not own entry or cash domain rules.
 *
 * Order (locked): relative → cash_order (0–1) → passport → entry
 */

var reminders = require("./reminders_lib.js")
var entry = require("./entry_rules_lib.js")
var cash = require("./cash_planner_lib.js")

/**
 * @param {object} tripPlain
 * @param {object[]} days
 * @param {object[]} partyTravelers
 * @param {object[]} partyDocuments
 * @param {object} entryPack
 * @param {object|null} [cashOpts]
 *   bank_order_scope_id — unique bank scope when known
 *   plan_scope_ids — all plan scopes; two or more names the ambiguity (C33)
 *   cash_plans — plain plan rows for this trip
 *   pack_version, home_currency, includeHomeCurrency
 */
function buildTripPromptBundle(
  tripPlain,
  days,
  partyTravelers,
  partyDocuments,
  entryPack,
  cashOpts
) {
  var relative = reminders.buildRelativeTripPrompts(tripPlain)

  var cashPrompts = []
  if (cashOpts) {
    var plans = Array.isArray(cashOpts.cash_plans) ? cashOpts.cash_plans : []
    var bankId = cashOpts.bank_order_scope_id
    var summaryOpts = {
      pack_version: cashOpts.pack_version || "",
      home_currency: cashOpts.home_currency || "USD",
      includeHomeCurrency: cashOpts.includeHomeCurrency === true,
    }
    if (bankId) summaryOpts.bank_order_scope_ids = [bankId]
    var summary = cash.summarizeForCashOrder(plans, summaryOpts)
    cashPrompts = cash.buildCashOrderPrompt(tripPlain, summary, {
      bank_order_scope_id: bankId,
      plan_scope_ids: cashOpts.plan_scope_ids,
    })
  }

  var passport = reminders.buildPassportTripPrompts(tripPlain, partyDocuments)
  var entryPrompts = entry.buildEntryPrompts(
    tripPlain,
    days,
    partyTravelers,
    partyDocuments,
    entryPack
  )
  return relative.concat(cashPrompts).concat(passport).concat(entryPrompts)
}

module.exports = {
  buildTripPromptBundle: buildTripPromptBundle,
}
