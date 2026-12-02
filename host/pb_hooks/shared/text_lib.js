/**
 * Column-width truncation. DETAIL_LIMIT is the tasks.detail width, one
 * number for entry, cash, and packing.
 */

var DETAIL_LIMIT = 1000

function truncate(text, limit, ellipsis) {
  var s = text == null ? "" : String(text)
  if (s.length <= limit) return s
  if (!ellipsis) return s.slice(0, limit)
  return s.slice(0, limit - ellipsis.length) + ellipsis
}

module.exports = {
  DETAIL_LIMIT: DETAIL_LIMIT,
  truncate: truncate,
}
