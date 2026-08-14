/**
 * NCL prohibited-name stub (Brief 07 K14). Fail-open: match → warning, else silent.
 * Not a full catalog. Escape wardrobe names stay clear.
 */

var PROHIBITED_NAMES = ["drone", "hoverboard", "irons", "electric scooter"]

function nclProhibitedWarnings(items) {
  var warnings = []
  var list = Array.isArray(items) ? items : []
  for (var i = 0; i < list.length; i++) {
    var raw = String((list[i] && list[i].name) || "")
    var lower = raw.toLowerCase()
    for (var n = 0; n < PROHIBITED_NAMES.length; n++) {
      if (lower.indexOf(PROHIBITED_NAMES[n]) >= 0) {
        warnings.push("ncl_prohibited:" + raw)
        break
      }
    }
  }
  return warnings
}

module.exports = {
  PROHIBITED_NAMES: PROHIBITED_NAMES,
  nclProhibitedWarnings: nclProhibitedWarnings,
}
