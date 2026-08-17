/// <reference path="../../pb_data/types.d.ts" />
/**
 * Caption descriptor. Day facts come from the subject row.
 */

var engine = require("./engine.js")
var captionLib = require("../caption_lib.js")
var daysLib = require("../days_caption_lib.js")

function render(row, provider) {
  if (!provider || typeof provider.generate !== "function") {
    throw new Error("caption render: provider required")
  }
  return provider.generate(row)
}

var descriptor = {
  collection: "captions",
  catalogTable: "CAPTION_OF",
  subjectAxis: "day",
  roles: ["hero"],
  packName: "caption_voice_pack",
  context: "self",
  provenanceFields: captionLib.PROVENANCE_FIELDS,
  transitions: captionLib.LEGAL_TRANSITIONS,
  coalescePolicy: "restamp-and-supersede",
  leaseMinutes: 10,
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

module.exports = engine.bind(descriptor, [captionLib, daysLib])
