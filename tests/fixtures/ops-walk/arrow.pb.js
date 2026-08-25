// Fixture, never executed. A wired half whose require shim is an arrow
// expression rather than a named declaration - the shape the closure walk used
// to read as a leaf.
const hookRequire = (name) => {
  return require(__hooks + "/" + name)
}

onRecordCreate((e) => {
  const lib = hookRequire("arrow_lib.js")
  lib.run(e)
})
