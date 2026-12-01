/**
 * The status ladder artwork and captions share, plus the per-asset extras
 * declared on pipeline/descriptors.js.
 *
 * Artwork forbids review -> requested and approved -> superseded. Captions
 * allow both. The base ladder is this file. The extras are descriptor data.
 */

function transitionsFor(descriptor) {
  var out = {
    requested: { generating: true, failed: true },
    generating: { review: true, approved: true, failed: true, requested: true },
    review: { approved: true, rejected: true },
    approved: { published: true },
    published: { superseded: true },
  }
  var extra = (descriptor && descriptor.extraTransitions) || {}
  var froms = Object.keys(extra)
  for (var i = 0; i < froms.length; i++) {
    var from = froms[i]
    var add = extra[from] || {}
    if (!out[from]) out[from] = {}
    var tos = Object.keys(add)
    for (var j = 0; j < tos.length; j++) {
      if (add[tos[j]]) out[from][tos[j]] = true
    }
  }
  return out
}

function provenanceFields(descriptor) {
  var listed = descriptor && descriptor.provenanceFields
  if (Array.isArray(listed)) return listed.slice()
  return [
    "prompt",
    "prompt_hash",
    "prompt_version",
    "provider_id",
    "model_id",
    "seed",
    "params_json",
  ]
}

module.exports = {
  transitionsFor: transitionsFor,
  provenanceFields: provenanceFields,
}
