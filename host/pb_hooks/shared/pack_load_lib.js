/**
 * Pack-object validation and the case-folded map lookup. Callers keep
 * their own error names; this file owns the shape.
 */

function requirePack(pack, spec) {
  var name = (spec && spec.name) || "loadPack"
  if (!pack || typeof pack !== "object") {
    throw new Error(name + ": pack object required")
  }
  if (!pack.pack_version) {
    throw new Error(name + ": pack_version required")
  }
  var arrays = (spec && spec.arrays) || []
  var i
  for (i = 0; i < arrays.length; i++) {
    if (!Array.isArray(pack[arrays[i]])) {
      throw new Error(name + ": " + arrays[i] + " array required")
    }
  }
  var objects = (spec && spec.objects) || []
  for (i = 0; i < objects.length; i++) {
    var value = pack[objects[i]]
    if (!value || typeof value !== "object" || Array.isArray(value)) {
      throw new Error(name + ": " + objects[i] + " object required")
    }
  }
  var numbers = (spec && spec.numbers) || []
  for (i = 0; i < numbers.length; i++) {
    var n = pack[numbers[i]]
    if (n == null || typeof n !== "number" || !isFinite(n)) {
      throw new Error(name + ": " + numbers[i] + " number required")
    }
  }
  return pack
}

function caseFoldIndex(map) {
  var index = {}
  var keys = Object.keys(map || {})
  for (var i = 0; i < keys.length; i++) {
    index[keys[i].toLowerCase()] = map[keys[i]]
  }
  return index
}

function lookupFolded(value, map, missing) {
  var s = value == null ? "" : String(value).trim()
  if (!s) return missing
  if (Object.prototype.hasOwnProperty.call(map, s)) return map[s]
  var index = caseFoldIndex(map)
  var lower = s.toLowerCase()
  if (Object.prototype.hasOwnProperty.call(index, lower)) return index[lower]
  return missing
}

module.exports = {
  requirePack: requirePack,
  caseFoldIndex: caseFoldIndex,
  lookupFolded: lookupFolded,
}
