// Fixture, never executed. A quoted .js name that is not a require target and
// names no file on disk. Over-approximating the walk may not turn this into a
// missing-file failure.
const label = "not_a_real_lib.js"
module.exports = { label }
