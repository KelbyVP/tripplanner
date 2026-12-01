/**
 * Packing stages B–J (Brief 07).
 * Requires packing_helpers.js. No database, no network, no clock.
 * recommendForTraveler is orchestration over a shared traveler state.
 */

var lib = require("../packing_helpers.js")
var attributes = require("../packing_attributes_pack.js")

function isWarmItemOnHotTrip(item, tHighMax) {
  var warmth = Number(item.attributes.warmth)
  return warmth >= attributes.warmth_over_min && tHighMax >= attributes.hot_trip_high_c
}

var FACETS = {
  formality: {
    covers: lib.coversFormality,
    stillOpen: function (occ) {
      return !occ.covered.formality
    },
    suggested: function (occ) {
      return lib.formalityCats(occ.need_formality)[0]
    },
  },
  warmth: {
    covers: lib.coversWarmth,
    stillOpen: function (occ) {
      return occ.need_warmth > 0 && !occ.covered.warmth
    },
    suggested: "jacket",
  },
  shell: {
    covers: lib.coversShell,
    stillOpen: function (occ) {
      return occ.need_shell && !occ.covered.shell
    },
    suggested: "outer",
  },
  foot_closed: {
    covers: lib.coversFootClosed,
    stillOpen: function (occ) {
      return occ.need_foot_closed && !occ.covered.foot_closed
    },
    suggested: "shoe",
  },
  foot_water: {
    covers: lib.coversFootWater,
    stillOpen: function (occ) {
      return occ.need_foot_water && !occ.covered.foot_water
    },
    suggested: "shoe",
  },
  swim: { suggested: "swim" },
  layer_span: { suggested: "shirt" },
}

function itemCoversNamedFacet(item, occ, facet) {
  var f = FACETS[facet]
  return !!(f && f.covers && f.covers(item, occ))
}

function facetStillOpen(occ, facet) {
  var f = FACETS[facet]
  return !!(f && f.stillOpen && f.stillOpen(occ))
}

function suggestedForFacet(facet, occ) {
  var f = FACETS[facet]
  if (!f) return "other"
  if (typeof f.suggested === "function") return f.suggested(occ || {})
  return f.suggested
}

function facetsItemCovers(item, occ) {
  var names = []
  var keys = Object.keys(FACETS)
  for (var i = 0; i < keys.length; i++) {
    var name = keys[i]
    var f = FACETS[name]
    if (!f.covers) continue
    if (f.covers(item, occ)) names.push(name)
  }
  return names
}

function markFacets(occ, names) {
  var list = Array.isArray(names) ? names : []
  for (var i = 0; i < list.length; i++) {
    occ.covered[list[i]] = true
  }
}

function itemCoversAnyOccasion(item, occasions) {
  for (var i = 0; i < occasions.length; i++) {
    if (facetsItemCovers(item, occasions[i]).length) return true
  }
  return false
}

function addInclude(state, item, extra) {
  extra = extra || {}
  var stapleAll = extra.staple === true
  var covers = []
  if (stapleAll) covers = state.allKeys.slice()
  var coverKeys = Array.isArray(extra.coverKeys) ? extra.coverKeys : []
  for (var c = 0; c < coverKeys.length; c++) {
    lib.uniquePush(covers, coverKeys[c])
  }
  var newFormality = countNewFormality(item, state.occasions)
  for (var i = 0; i < state.occasions.length; i++) {
    var occ = state.occasions[i]
    var names = facetsItemCovers(item, occ)
    if (!names.length) continue
    markFacets(occ, names)
    if (!stapleAll) lib.uniquePush(covers, occ.key)
  }
  if (!covers.length) return null
  state.included[item.id] = true
  var line = {
    item_id: item.id,
    name: item.name,
    category: item.category,
    decision: "include",
    reason: extra.reason || "",
    covers_occasion_ids: covers,
    roles: item.roles.slice(),
  }
  if (extra.staple) line._staple = true
  if (newFormality > 0) line._formalityAnchor = true
  state.lines.push(line)
  return line
}

function unusedItems(items, included) {
  var out = []
  for (var i = 0; i < items.length; i++) {
    if (!included[items[i].id]) out.push(items[i])
  }
  return out
}

function countNewFormality(item, occasions) {
  var n = 0
  for (var i = 0; i < occasions.length; i++) {
    var occ = occasions[i]
    if (!occ.covered.formality && lib.coversFormality(item, occ)) n++
  }
  return n
}

function scoreStageC(item, occasions, colorBase, lines, tHighMax) {
  var neu = countNewFormality(item, occasions)
  var score = lib.SCORE_NEW_FORMALITY_OCC * neu
  var col = String(item.attributes.color_family || "")
  if (col === colorBase) score += lib.SCORE_BASE_MATCH
  if (lib.NEUTRAL_COLORS.indexOf(col) >= 0) score += lib.SCORE_NEUTRAL_COLOR
  if (lib.formalityOfItem(item) >= 3) score += lib.SCORE_MULTI_FORMALITY_BAND
  if (isWarmItemOnHotTrip(item, tHighMax)) score -= lib.PENALTY_WARMTH_OVER
  var haveCat = false
  for (var i = 0; i < lines.length; i++) {
    if (lines[i].category === item.category) haveCat = true
  }
  if (haveCat) score -= lib.PENALTY_ALREADY_HAVE_CAT
  return { score: score, neu: neu }
}

function pickBest(cands, cmp) {
  if (!cands.length) return null
  var copy = cands.slice()
  copy.sort(cmp)
  return copy[0]
}

function pushGap(gaps, kind, occ, reason, keys) {
  gaps.push({
    id: "gap-" + kind + "-" + (occ && occ.key ? occ.key : String(gaps.length)),
    kind: kind,
    formality: occ && occ.need_formality != null ? occ.need_formality : 0,
    suggested_category: suggestedForFacet(kind, occ || {}),
    reason: reason,
    closes_occasion_ids: keys || (occ ? [occ.key] : []),
  })
}

function leaveOutReason(item, lines, tHighMax, colorBase) {
  if (isWarmItemOnHotTrip(item, tHighMax)) {
    return attributes.leave_out_warm_reason
  }
  if (item.category === "underwear" || item.category === "sleep") {
    return "Spare cap — enough underwear/sleep already included."
  }
  if (lib.formalityOfItem(item) < 1) {
    return "No occasion needs this formality."
  }
  var same = 0
  for (var i = 0; i < lines.length; i++) {
    if (lines[i].category === item.category) same++
  }
  if (same >= 2) return "Duplicate; multi-cover item preferred."
  var col = String(item.attributes.color_family || "")
  if (col && lib.NEUTRAL_COLORS.indexOf(col) < 0 && col !== colorBase) {
    return "Off color base."
  }
  return "Not required after multi-cover selection."
}

function buildReason(line, item, occasions) {
  if (line._staple && line.reason) return String(line.reason).slice(0, 200)
  var f = lib.formalityOfItem(item)
  var n = line.covers_occasion_ids.length
  var sample = []
  for (var i = 0; i < line.covers_occasion_ids.length && sample.length < 3; i++) {
    sample.push(lib.labelForKey(line.covers_occasion_ids[i], occasions))
  }
  var extra = line.roles.length ? line.roles.join(", ") : ""
  var s =
    item.name +
    " — formality " +
    f +
    " for " +
    n +
    " occasions (" +
    sample.join(", ") +
    ")."
  if (extra) s += " " + extra + "."
  if (s.length > 200) s = s.slice(0, 200)
  return s
}

function unusedOf(state) {
  return unusedItems(state.wrapped, state.included)
}

function lineItem(state, line) {
  return lib.findWrapped(line.item_id, state.wrapped)
}

function hasIncludedMatching(state, pred) {
  for (var i = 0; i < state.lines.length; i++) {
    var w = lineItem(state, state.lines[i])
    if (w && pred(w)) return true
  }
  return false
}

function anyFormalityOpen(occasions) {
  for (var o = 0; o < occasions.length; o++) {
    if (!occasions[o].covered.formality) return true
  }
  return false
}

function candidateItems(input, travelerId) {
  var allItems = Array.isArray(input.items) ? input.items : []
  var wrapped = []
  for (var i = 0; i < allItems.length; i++) {
    var w = lib.wrapItem(allItems[i])
    if (travelerId && w.traveler !== travelerId) continue
    if (!travelerId && w.traveler) continue
    if (!lib.isCandidate(w)) continue
    wrapped.push(w)
  }
  return wrapped
}

function spareTargets(laundry, nights, emptyOccasions) {
  var divisor = laundry ? lib.SPARE_TOPS_DIVISOR_LAUNDRY : lib.SPARE_TOPS_DIVISOR_NO_LAUNDRY
  var targets = {
    spareTopsTarget: Math.min(lib.SPARE_TOPS_CAP, nights > 0 ? Math.ceil(nights / divisor) : 0),
    spareBottomsTarget: laundry ? lib.SPARE_BOTTOMS_LAUNDRY : lib.SPARE_BOTTOMS_BASE,
    spareUnderwearTarget: Math.min(nights, lib.SPARE_UNDERWEAR_CAP),
    spareSleepTarget: laundry ? lib.SPARE_SLEEP_LAUNDRY : lib.SPARE_SLEEP_BASE,
  }
  if (emptyOccasions || nights < 1) {
    targets.spareTopsTarget = 0
    targets.spareBottomsTarget = 0
    targets.spareUnderwearTarget = 0
    targets.spareSleepTarget = 0
  }
  return targets
}

function prepareTravelerState(input, travelerId, pack, climate, nights) {
  var prefsIn = input.prefs || {}
  var laundry = prefsIn.laundry === true
  var wrapped = candidateItems(input, travelerId)
  var dayById = lib.indexDays(input.days)
  var occasions = lib.buildOccasionViews(input.occasions, dayById, pack)
  var warnings = []
  var emptyLibrary = wrapped.length === 0
  var emptyOccasions = occasions.length === 0
  if (emptyLibrary) warnings.push("empty_library")
  if (emptyOccasions) warnings.push("empty_occasions")
  var spares = spareTargets(laundry, nights, emptyOccasions)
  var spareTopsTarget = spares.spareTopsTarget
  var spareBottomsTarget = spares.spareBottomsTarget
  var spareUnderwearTarget = spares.spareUnderwearTarget
  var spareSleepTarget = spares.spareSleepTarget

  var allKeys = []
  for (var k = 0; k < occasions.length; k++) lib.uniquePush(allKeys, occasions[k].key)

  return {
    input: input,
    travelerId: travelerId,
    pack: pack,
    climate: climate,
    nights: nights,
    prefsIn: prefsIn,
    laundry: laundry,
    wrapped: wrapped,
    occasions: occasions,
    warnings: warnings,
    emptyLibrary: emptyLibrary,
    emptyOccasions: emptyOccasions,
    spareTopsTarget: spareTopsTarget,
    spareBottomsTarget: spareBottomsTarget,
    spareUnderwearTarget: spareUnderwearTarget,
    spareSleepTarget: spareSleepTarget,
    colorBase: prefsIn.color_base ? String(prefsIn.color_base) : "navy",
    included: {},
    lines: [],
    gaps: [],
    leaveOut: [],
    tHighMax: climate.t_high_c_max,
    tLowMin: climate.t_low_c_min,
    allKeys: allKeys,
  }
}

function stageB(state) {
  state.colorBase = lib.pickColorBase(state.prefsIn, state.wrapped)
}

function pickStageCItem(state) {
  var unused = unusedOf(state)
  var best = null
  var bestMeta = null
  for (var u = 0; u < unused.length; u++) {
    var meta = scoreStageC(
      unused[u],
      state.occasions,
      state.colorBase,
      state.lines,
      state.tHighMax
    )
    if (
      !best ||
      meta.score > bestMeta.score ||
      (meta.score === bestMeta.score && lib.cmpItem(unused[u], best) < 0)
    ) {
      best = unused[u]
      bestMeta = meta
    }
  }
  if (!best || bestMeta.neu === 0) return null
  return best
}

function stageC(state) {
  var guard = 0
  while (guard < attributes.stage_c_max_iterations) {
    guard++
    if (!anyFormalityOpen(state.occasions)) break
    var best = pickStageCItem(state)
    if (!best) break
    addInclude(state, best)
  }
}

function closeOpenFacet(state, occ, facet) {
  for (var li = 0; li < state.lines.length; li++) {
    var haveItem = lineItem(state, state.lines[li])
    if (!haveItem) continue
    var names = facetsItemCovers(haveItem, occ)
    if (names.indexOf(facet) < 0) continue
    markFacets(occ, names)
    lib.uniquePush(state.lines[li].covers_occasion_ids, occ.key)
  }
  if (!facetStillOpen(occ, facet)) return
  var facetCands = unusedOf(state).filter(function (it) {
    return itemCoversNamedFacet(it, occ, facet)
  })
  var pick = pickBest(facetCands, lib.cmpItem)
  if (pick) {
    addInclude(state, pick)
  } else {
    pushGap(
      state.gaps,
      facet,
      occ,
      "No item covers " + facet + " for " + (occ.label || occ.key),
      [occ.key]
    )
  }
}

function stageD(state) {
  var names = Object.keys(FACETS)
  for (var oi = 0; oi < state.occasions.length; oi++) {
    for (var fi = 0; fi < names.length; fi++) {
      var name = names[fi]
      if (name === "formality") continue
      var f = FACETS[name]
      if (!f.covers || !f.stillOpen) continue
      closeOpenFacet(state, state.occasions[oi], name)
    }
  }
}

function tryIncludeBest(state, pred, extra) {
  extra = extra || {}
  var pick = pickBest(
    unusedOf(state).filter(function (it) {
      if (!pred(it)) return false
      if (extra.staple) return true
      return itemCoversAnyOccasion(it, state.occasions)
    }),
    lib.cmpItem
  )
  return !!(pick && addInclude(state, pick, extra))
}

function stageE(state) {
  if (state.tHighMax - state.tLowMin < lib.CLIMATE_SPAN_LAYER_C) return
  var hasBase = hasIncludedMatching(state, lib.isClimateBase)
  var hasMid = hasIncludedMatching(state, lib.isMidOuter)
  if (!hasBase && tryIncludeBest(state, lib.isClimateBase)) hasBase = true
  if (!hasMid && tryIncludeBest(state, lib.isMidOuter)) hasMid = true
  if (!hasBase || !hasMid) {
    pushGap(
      state.gaps,
      "layer_span",
      null,
      "Trip climate span needs a base layer and a mid/outer layer.",
      state.allKeys.slice()
    )
  }
}

function countCategory(state, cats) {
  var n = 0
  for (var ci = 0; ci < state.lines.length; ci++) {
    if (cats.indexOf(state.lines[ci].category) >= 0) n++
  }
  return n
}

function fillSpare(state, spec) {
  var have = countCategory(state, spec.cats)
  var pool = unusedOf(state)
    .filter(function (it) {
      return spec.cats.indexOf(it.category) >= 0
    })
    .sort(function (a, b) {
      var c = lib.cmpText(a.name, b.name)
      if (c) return c
      return lib.cmpText(a.id, b.id)
    })
  var pi = 0
  while (have < spec.target && pi < pool.length) {
    var extra = spec.staple
      ? {
          staple: true,
          reason:
            spec.label +
            " spare " +
            (have + 1) +
            "/" +
            spec.target +
            " for " +
            state.nights +
            "-night trip.",
        }
      : undefined
    if (addInclude(state, pool[pi], extra)) have++
    pi++
  }
  if (have < spec.target) state.warnings.push(spec.warningKey)
}

function stageF(state) {
  var passes = [
    {
      cats: ["shirt", "top"],
      target: state.spareTopsTarget,
      staple: false,
      label: "Tops",
      warningKey: "spare_tops_short",
    },
    {
      cats: ["bottom"],
      target: state.spareBottomsTarget,
      staple: false,
      label: "Bottoms",
      warningKey: "spare_bottoms_short",
    },
    {
      cats: ["underwear"],
      target: state.spareUnderwearTarget,
      staple: true,
      label: "Underwear",
      warningKey: "spare_underwear_short",
    },
    {
      cats: ["sleep"],
      target: state.spareSleepTarget,
      staple: true,
      label: "Sleep",
      warningKey: "spare_sleep_short",
    },
  ]
  for (var i = 0; i < passes.length; i++) fillSpare(state, passes[i])
}

function collectSwimKeys(occasions) {
  var swimOccs = []
  for (var gi = 0; gi < occasions.length; gi++) {
    var gocc = occasions[gi]
    var gtags = Array.isArray(gocc.band.port_tags) ? gocc.band.port_tags : []
    if (gocc.kind === "pool") lib.uniquePush(swimOccs, gocc.key)
    else if (gocc.raw.exposure === "outdoor" && gtags.indexOf("water") >= 0) {
      lib.uniquePush(swimOccs, gocc.key)
    }
  }
  return swimOccs
}

function stageG(state) {
  var swimOccs = collectSwimKeys(state.occasions)
  if (!swimOccs.length) return
  var hasSwim = false
  for (var sl = 0; sl < state.lines.length; sl++) {
    var sw = lineItem(state, state.lines[sl])
    if (sw && lib.isSwim(sw)) {
      hasSwim = true
      for (var sk = 0; sk < swimOccs.length; sk++) {
        lib.uniquePush(state.lines[sl].covers_occasion_ids, swimOccs[sk])
      }
    }
  }
  if (hasSwim) return
  var swimPick = pickBest(unusedOf(state).filter(lib.isSwim), lib.cmpItem)
  if (swimPick) {
    addInclude(state, swimPick, { coverKeys: swimOccs })
  } else {
    pushGap(state.gaps, "swim", null, "No swim item for pool or water port.", swimOccs)
  }
}

function stageH(state) {
  var leftover = unusedOf(state)
  for (var h = 0; h < leftover.length; h++) {
    state.leaveOut.push({
      item_id: leftover[h].id,
      name: leftover[h].name,
      reason: leaveOutReason(
        leftover[h],
        state.lines,
        state.tHighMax,
        state.colorBase
      ),
    })
  }
}

function stageI(state) {
  for (var ri = 0; ri < state.lines.length; ri++) {
    var rw = lineItem(state, state.lines[ri])
    if (!rw) continue
    if (
      state.lines[ri]._formalityAnchor &&
      state.lines[ri].roles.indexOf("formality_anchor") < 0
    ) {
      state.lines[ri].roles.push("formality_anchor")
    }
    if (
      String(rw.attributes.color_family || "") === state.colorBase &&
      state.lines[ri].roles.indexOf("color_anchor") < 0
    ) {
      state.lines[ri].roles.push("color_anchor")
    }
    state.lines[ri].reason = buildReason(state.lines[ri], rw, state.occasions)
    delete state.lines[ri]._staple
    delete state.lines[ri]._formalityAnchor
  }
}

function stageJ(state) {
  for (var fj = 0; fj < state.occasions.length; fj++) {
    if (!state.occasions[fj].covered.formality) {
      pushGap(
        state.gaps,
        "formality",
        state.occasions[fj],
        "No item covers formality " +
          state.occasions[fj].need_formality +
          " for " +
          (state.occasions[fj].label || state.occasions[fj].key),
        [state.occasions[fj].key]
      )
    }
  }
}

function leaveOutEmptyOccasions(state) {
  for (var e = 0; e < state.wrapped.length; e++) {
    state.leaveOut.push({
      item_id: state.wrapped[e].id,
      name: state.wrapped[e].name,
      reason: "No occasions to cover",
    })
  }
}

function finishPlan(state) {
  var underwearCount = 0
  var sleepCount = 0
  var includedWrapped = []
  for (var lc = 0; lc < state.lines.length; lc++) {
    if (state.lines[lc].category === "underwear") underwearCount++
    if (state.lines[lc].category === "sleep") sleepCount++
    var inc = lineItem(state, state.lines[lc])
    if (inc) includedWrapped.push(inc)
  }

  var warnings = state.warnings.slice()
  var nclHits = lib.nclProhibitedWarnings(state.wrapped)
  for (var nw = 0; nw < nclHits.length; nw++) lib.uniquePush(warnings, nclHits[nw])

  var stats = {
    nights: state.nights,
    include_count: state.lines.length,
    gap_count: state.gaps.length,
    leave_out_count: state.leaveOut.length,
    underwear_count: underwearCount,
    sleep_count: sleepCount,
    spare_tops_target: state.spareTopsTarget,
    spare_bottoms_target: state.spareBottomsTarget,
    spare_underwear_target: state.spareUnderwearTarget,
    spare_sleep_target: state.spareSleepTarget,
    t_low_c_min: state.tLowMin,
    t_high_c_max: state.tHighMax,
    color_base: state.colorBase,
    warnings: warnings,
  }
  if (lib.weightSumIfPresent(state.wrapped) != null) {
    var packed = lib.weightSumIfPresent(includedWrapped)
    stats.weight_g = packed == null ? 0 : packed
  }

  var plan = {
    trip_id: lib.asId(state.input.trip && (state.input.trip.id || state.input.trip)),
    scope_id: lib.asId(state.input.scope_id || state.input.scope),
    traveler_id: state.travelerId,
    status: "draft",
    user_edited: false,
    engine_version: lib.ACTIVE_PACKING_ENGINE_VERSION,
    climate_pack_version: state.pack.pack_version || lib.ACTIVE_CLIMATE_PACK_VERSION,
    prefs: { laundry: state.laundry, color_base: state.colorBase },
    lines: state.lines,
    leave_out: state.leaveOut,
    gaps: state.gaps,
    stats: stats,
    notes: "",
  }
  lib.validatePlanDraft(plan, { throwIfInvalid: true })
  return plan
}

function recommendForTraveler(input, travelerId, pack, climate, nights) {
  var state = prepareTravelerState(input, travelerId, pack, climate, nights)
  if (state.emptyOccasions) {
    leaveOutEmptyOccasions(state)
  } else {
    stageB(state)
    stageC(state)
    stageD(state)
    stageE(state)
    stageF(state)
    stageG(state)
    stageH(state)
    stageI(state)
    stageJ(state)
  }
  return finishPlan(state)
}

module.exports = {
  recommendForTraveler: recommendForTraveler,
  prepareTravelerState: prepareTravelerState,
  stageB: stageB,
  stageC: stageC,
  stageD: stageD,
  stageE: stageE,
  stageF: stageF,
  stageG: stageG,
  stageH: stageH,
  stageI: stageI,
  stageJ: stageJ,
  isWarmItemOnHotTrip: isWarmItemOnHotTrip,
  itemCoversNamedFacet: itemCoversNamedFacet,
  facetStillOpen: facetStillOpen,
  suggestedForFacet: suggestedForFacet,
}
