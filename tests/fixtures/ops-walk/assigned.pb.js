// Fixture, never executed. A wired half whose require shim is a function
// expression assigned to a var, and a second one hung off module.exports.
var hookRequire = function (name) {
  return require(__hooks + "/" + name)
}
module.exports.load = function (name) {
  return require(__hooks + "/" + name)
}

onRecordUpdate(() => {
  hookRequire("assigned_lib.js")
  module.exports.load("arrow_lib.js")
})
