/**
 * Day math. reminders_lib.js used to own these and every other library
 * reached them through it. The functions are the same ones; the file is
 * the home.
 */

function parseUTC(iso) {
  if (!iso || typeof iso !== "string") return null
  var m = /^(\d{4})-(\d{2})-(\d{2})/.exec(iso)
  if (!m) return null
  var y = Number(m[1])
  var mo = Number(m[2]) - 1
  var d = Number(m[3])
  var dt = new Date(Date.UTC(y, mo, d))
  if (dt.getUTCFullYear() !== y || dt.getUTCMonth() !== mo || dt.getUTCDate() !== d) {
    return null
  }
  return dt
}

function formatUTC(dt) {
  var y = dt.getUTCFullYear()
  var m = String(dt.getUTCMonth() + 1)
  if (m.length < 2) m = "0" + m
  var d = String(dt.getUTCDate())
  if (d.length < 2) d = "0" + d
  return y + "-" + m + "-" + d
}

function daysBetween(a, b) {
  var da = parseUTC(a)
  var db = parseUTC(b)
  if (!da || !db) return null
  return Math.round((db - da) / 86400000)
}

function addDays(iso, days) {
  var dt = parseUTC(iso)
  if (!dt) return null
  if (typeof days !== "number" || !isFinite(days)) return null
  dt.setUTCDate(dt.getUTCDate() + Math.trunc(days))
  return formatUTC(dt)
}

/** ISO date compare. -1, 0, 1. Empty sorts before any date. */
function cmpDate(a, b) {
  if (a < b) return -1
  if (a > b) return 1
  return 0
}

module.exports = {
  parseUTC: parseUTC,
  formatUTC: formatUTC,
  daysBetween: daysBetween,
  addDays: addDays,
  cmpDate: cmpDate,
}
