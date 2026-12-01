/**
 * The fact list, the emptiness checks, and the season line that artwork
 * prompts and captions both derived from a subject row.
 */

function isEmptyValue(v) {
  return v == null || v === ""
}

function nonEmpty(s) {
  return s != null && String(s) !== ""
}

function subjectFacts(collection, row, spec) {
  if (!row || !spec || !Array.isArray(spec.facts)) return []
  var out = []
  for (var i = 0; i < spec.facts.length; i++) {
    var name = spec.facts[i]
    var value = row[name]
    if (isEmptyValue(value)) continue
    out.push({ name: name, value: value })
  }
  return out
}

function seasonFromDate(date) {
  var raw = String(date || "")
  var m = Number(raw.slice(5, 7))
  if (!isFinite(m) || m < 1) return ""
  if (m === 9 || m === 10) return "early autumn light"
  if (m === 11) return "late autumn light"
  if (m === 12 || m === 1 || m === 2) return "winter light"
  if (m === 3 || m === 4 || m === 5) return "spring light"
  if (m === 6 || m === 7 || m === 8) return "summer light"
  return ""
}

module.exports = {
  isEmptyValue: isEmptyValue,
  nonEmpty: nonEmpty,
  subjectFacts: subjectFacts,
  seasonFromDate: seasonFromDate,
}
