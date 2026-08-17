/// <reference path="../../pb_data/types.d.ts" />
/**
 * Artwork descriptor. Days read facts from the subject row; occasions
 * read them from the PARENT_OF day.
 */

var engine = require("./engine.js")
var promptLib = require("../artwork_prompt_lib.js")

function render(row, provider) {
  if (!provider || typeof provider.generate !== "function") {
    throw new Error("artwork render: provider required")
  }
  return provider.generate(row)
}

var descriptor = {
  collection: "artworks",
  catalogTable: "ARTWORK_OF",
  subjectAxis: "stop",
  roles: ["postcard"],
  packName: "artwork_style_pack",
  context: {
    days: "self",
    occasions: "parent",
  },
  provenanceFields: promptLib.PROVENANCE_FIELDS,
  transitions: {
    requested: { generating: true, failed: true },
    generating: { review: true, approved: true, failed: true, requested: true },
    review: { approved: true, rejected: true },
    approved: { published: true },
    published: { superseded: true },
  },
  coalescePolicy: "skip-if-live",
  leaseMinutes: 20,
  render: render,
  publish: {
    materialize: function () {
      return null
    },
    writeManifest: function () {
      return null
    },
    reconcileFiles: function () {
      return null
    },
  },
}

module.exports = engine.bind(descriptor, promptLib)
