// Fixture, never executed. A literal require of a file that is not on disk -
// the hard failure the walk must keep reporting.
const gone = require(`${__hooks}/absent_lib.js`)
module.exports = { gone }
