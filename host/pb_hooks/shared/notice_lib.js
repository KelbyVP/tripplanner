/**
 * The one declared shape of a notice. concern_key, title, and module are
 * required. remediation_days and buffer_days default to 0.
 */

function makeNotice(fields) {
  var f = fields || {}
  var missing = []
  var required = ["concern_key", "title", "module"]
  for (var i = 0; i < required.length; i++) {
    if (!f[required[i]]) missing.push(required[i])
  }
  if (missing.length) {
    throw new Error("makeNotice: notice needs " + missing.join(", "))
  }
  var out = {}
  var keys = Object.keys(f)
  for (var k = 0; k < keys.length; k++) out[keys[k]] = f[keys[k]]
  if (out.remediation_days == null) out.remediation_days = 0
  if (out.buffer_days == null) out.buffer_days = 0
  return out
}

module.exports = {
  makeNotice: makeNotice,
}
