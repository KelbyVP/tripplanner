/// <reference path="../../pb_data/types.d.ts" />
/**
 * Shared derivation engine. Descriptors name the context source;
 * this file resolves it once, then delegates fill to the domain lib.
 */

var CONTEXT_MODES = { self: true, parent: true, children: true }

function asId(val) {
  if (val == null || val === "") return ""
  if (typeof val === "string") return val
  if (typeof val === "number") return String(val)
  if (val.id) return String(val.id)
  return ""
}

function copyOwn(from, onto) {
  if (!from || typeof from !== "object") return onto
  var keys = Object.keys(from)
  for (var i = 0; i < keys.length; i++) {
    onto[keys[i]] = from[keys[i]]
  }
  return onto
}

function contextMode(descriptor, subjectCollection) {
  var ctx = descriptor && descriptor.context
  if (ctx == null || ctx === "") return "self"
  if (typeof ctx === "string") return ctx
  if (typeof ctx === "object") {
    if (subjectCollection && ctx[subjectCollection]) return ctx[subjectCollection]
    if (ctx.facts) return ctx.facts
  }
  return "self"
}

function childRelations(parentCollection, catalog) {
  var parentOf = (catalog && catalog.PARENT_OF) || {}
  var names = Object.keys(parentOf)
  var out = []
  for (var i = 0; i < names.length; i++) {
    var spec = parentOf[names[i]]
    if (spec && spec.collection === parentCollection) {
      out.push({ collection: names[i], field: spec.field })
    }
  }
  return out
}

function childFactNames(parentCollection, opts, catalog, descriptor) {
  if (opts && Array.isArray(opts.childFacts) && opts.childFacts.length) {
    return opts.childFacts
  }
  if (!descriptor || descriptor.catalogTable !== "CAPTION_OF") return []
  var captionOf = catalog && catalog.CAPTION_OF && catalog.CAPTION_OF[parentCollection]
  if (captionOf && Array.isArray(captionOf.occasionFacts)) {
    return captionOf.occasionFacts
  }
  return []
}

function pickFacts(row, names) {
  if (!names.length) return row
  var item = {}
  for (var i = 0; i < names.length; i++) {
    var name = names[i]
    var value = row[name]
    if (value != null && value !== "") item[name] = value
  }
  return item
}

function foldChildren(row, subjectCollection, opts, descriptor) {
  var catalog = (opts && opts.catalog) || require("../catalog.js")
  var parentId = asId(row && (row.id || row.subject_id))
  var childRows = (opts && opts.children) || []
  var relations = childRelations(subjectCollection, catalog)
  var factNames = childFactNames(subjectCollection, opts, catalog, descriptor)
  var folded = []
  for (var i = 0; i < childRows.length; i++) {
    var child = childRows[i]
    if (!child) continue
    if (relations.length && parentId) {
      var keep = false
      for (var r = 0; r < relations.length; r++) {
        if (asId(child[relations[r].field]) === parentId) {
          keep = true
          break
        }
      }
      if (!keep) continue
    } else if (relations.length && !parentId) {
      continue
    }
    folded.push(pickFacts(child, factNames))
  }
  var promptLib = (opts && opts.promptLib) || require("../artwork_prompt_lib.js")
  var base =
    promptLib && typeof promptLib.contextFromSubject === "function"
      ? promptLib.contextFromSubject(row) || {}
      : {}
  base.children = folded
  return base
}

function resolveContext(descriptor, subjectCollection, row, opts) {
  var mode = contextMode(descriptor, subjectCollection)
  if (!CONTEXT_MODES[mode]) {
    throw new Error("unknown context mode: " + mode)
  }
  var promptLib = (opts && opts.promptLib) || require("../artwork_prompt_lib.js")
  if (mode === "parent") return promptLib.contextFromOccasion(row)
  if (mode === "children") return foldChildren(row, subjectCollection, opts, descriptor)
  return promptLib.contextFromSubject(row)
}

function fill(descriptor, row, spec, packOrStyle, contextOrExtra, extra) {
  var passedContext = null
  var opts = extra
  if (contextOrExtra && typeof contextOrExtra === "object" && !Array.isArray(contextOrExtra)) {
    if (
      Object.prototype.hasOwnProperty.call(contextOrExtra, "season") ||
      Object.prototype.hasOwnProperty.call(contextOrExtra, "timeOfDay") ||
      Object.prototype.hasOwnProperty.call(contextOrExtra, "place") ||
      Object.prototype.hasOwnProperty.call(contextOrExtra, "facts_hash") ||
      Object.prototype.hasOwnProperty.call(contextOrExtra, "slot")
    ) {
      passedContext = contextOrExtra
    } else {
      opts = contextOrExtra
    }
  } else if (Array.isArray(contextOrExtra)) {
    opts = { ledger: contextOrExtra }
  }
  var collection = row && row.subject_collection
  var resolved = passedContext != null ? passedContext : resolveContext(descriptor, collection, row, opts)
  if (descriptor && descriptor.collection === "captions") {
    var captionLib = require("../caption_lib.js")
    var ledger = (opts && opts.ledger) || []
    return captionLib.fillCaptionCreate(row, spec, packOrStyle, resolved, ledger)
  }
  var artworkLib = require("../artwork_prompt_lib.js")
  var packOverride = opts && opts.packOverride
  return artworkLib.fillArtworkCreate(row, spec, packOrStyle, resolved, packOverride)
}

function bind(descriptor, extras) {
  var out = {}
  copyOwn(descriptor, out)
  if (Array.isArray(extras)) {
    for (var i = 0; i < extras.length; i++) copyOwn(extras[i], out)
  } else {
    copyOwn(extras, out)
  }
  out.descriptor = descriptor
  out.resolveContext = function (subjectCollection, row, opts) {
    return resolveContext(descriptor, subjectCollection, row, opts)
  }
  out.fill = function (row, spec, packOrStyle, contextOrExtra, extra) {
    return fill(descriptor, row, spec, packOrStyle, contextOrExtra, extra)
  }
  return out
}

module.exports = {
  bind: bind,
  contextMode: contextMode,
  fill: fill,
  resolveContext: resolveContext,
}
