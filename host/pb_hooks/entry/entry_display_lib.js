/**
 * Prepare-screen rows from the entry pack's prepare_display block.
 * The Qt EntryRulesEvaluator reads the same block and the same vectors.
 */

function pad2(n) {
  return n < 10 ? "0" + n : String(n)
}

function addMonths(iso, months) {
  var parts = String(iso || "").split("-")
  if (parts.length !== 3) return ""
  var year = Number(parts[0])
  var month = Number(parts[1])
  var day = Number(parts[2])
  if (!year || !month || !day) return ""
  var index = year * 12 + (month - 1) + months
  var nextYear = Math.floor(index / 12)
  var nextMonth = index % 12
  var dim = new Date(Date.UTC(nextYear, nextMonth + 1, 0)).getUTCDate()
  var nextDay = day > dim ? dim : day
  return nextYear + "-" + pad2(nextMonth + 1) + "-" + pad2(nextDay)
}

function displayOf(regime, nationality) {
  var by = regime.by_nationality || {}
  if (by[nationality]) return by[nationality]
  if (nationality !== "US" && regime.non_us_eta) return regime.non_us_eta
  return regime.default || null
}

function regimeFor(regimes, country) {
  for (var i = 0; i < regimes.length; i++) {
    var matches = regimes[i].match_countries || []
    if (matches.indexOf(country) >= 0) return regimes[i]
  }
  return null
}

function evaluatePrepare(pack, input) {
  var display = (pack && pack.prepare_display) || {}
  var passport = display.passport || {}
  var months = Number(passport.months_after_trip_end || 0)
  var required = addMonths(input.trip_end, months)
  var expiry = input.passport_expiry || ""
  var passportOk = expiry && required && expiry >= required
  var detail = String(passport.detail_template || "").replace("{date}", required)
  var rows = [
    {
      country: passport.country_label || "",
      requirement_type: passport.requirement_type || "",
      status: passportOk ? passport.valid_status : passport.needed_status,
      chip_label: passport.chip_label || "",
      details: detail,
    },
  ]
  var skip = {}
  var hidden = display.non_regime_countries || []
  for (var h = 0; h < hidden.length; h++) skip[hidden[h]] = true
  var seen = {}
  var regimes = display.regimes || []
  var fallback = display.fallback || {}
  var countries = input.countries || []
  for (var c = 0; c < countries.length; c++) {
    var country = String(countries[c] || "").trim()
    if (!country || skip[country] || seen[country]) continue
    seen[country] = true
    var regime = regimeFor(regimes, country)
    var chosen = regime ? displayOf(regime, input.nationality || "") : null
    if (!chosen) {
      rows.push({
        country: country,
        requirement_type: fallback.requirement_type || "",
        status: fallback.status || "",
        chip_label: fallback.chip_label || "",
        details: fallback.details || "",
      })
      continue
    }
    rows.push({
      country: country,
      requirement_type: regime.requirement_type || "",
      status: chosen.status || "",
      chip_label: chosen.chip_label || "",
      details: chosen.details || "",
    })
  }
  return rows
}

module.exports = {
  addMonths: addMonths,
  evaluatePrepare: evaluatePrepare,
}
