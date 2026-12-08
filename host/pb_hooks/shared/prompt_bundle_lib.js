/// <reference path="../../pb_data/types.d.ts" />
/**
 * Prompt pipeline orchestrator (Brief 04 cleanup).
 * Owns concat order only — does not own entry or cash domain rules.
 *
 * Order (locked): relative → cash_order (0–1) → passport → entry
 */

var reminders = require("../reminders/reminders_lib.js")
var entry = require("../entry/entry_rules_lib.js")
var cash = require("../cash/cash_planner_lib.js")

/**
 * @param {object} tripPlain
 * @param {object[]} days
 * @param {object[]} partyTravelers
 * @param {object[]} partyDocuments
 * @param {object} entryPack
 * @param {object|null} [cashOpts]
 *   cash_order_prompt — already-built prompt (ambiguous bank)
 *   bank_order_scope_id — required for cash_order emission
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
  if (cashOpts && cashOpts.cash_order_prompt) {
    cashPrompts = [cashOpts.cash_order_prompt]
  } else if (cashOpts && cashOpts.bank_order_scope_id) {
    var plans = Array.isArray(cashOpts.cash_plans) ? cashOpts.cash_plans : []
    // summarizeForCashOrder filters by bank_order_scope_ids once
    var summary = cash.summarizeForCashOrder(plans, {
      bank_order_scope_ids: [cashOpts.bank_order_scope_id],
      pack_version: cashOpts.pack_version || "",
      home_currency: cashOpts.home_currency || "USD",
      includeHomeCurrency: cashOpts.includeHomeCurrency === true,
    })
    cashPrompts = cash.buildCashOrderPrompt(tripPlain, summary, {
      bank_order_scope_id: cashOpts.bank_order_scope_id,
    })
  }

  var passport = reminders.buildPassportTripPrompts(tripPlain, partyDocuments)
  var entryPrompts = entry.buildEntryPrompts(
    tripPlain,
    days,
    partyTravelers,
    partyDocuments,
    entryPack,
    { allowUnmapped: true }
  )
  return relative.concat(cashPrompts).concat(passport).concat(entryPrompts)
}

module.exports = {
  buildTripPromptBundle: buildTripPromptBundle,
}
