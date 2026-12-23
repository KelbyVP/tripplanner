/// <reference path="../../pb_data/types.d.ts" />
var referenceLib = require("./reference_lib.js")
var scopeLib = require("../shared/scope_lib.js")
var packLib = require("../shared/pack_lib.js")
var common = require("./route_common.js")

var callerId = common.callerId
var badRequest = common.badRequest
var queryOf = common.queryOf
var deviceHeaderOf = common.deviceHeaderOf
var assertActiveDevice = common.assertActiveDevice

function getReference(e) {
  var userId = callerId(e)
  if (!userId) throw new ForbiddenError("authentication required")
  assertActiveDevice(e.app, userId, deviceHeaderOf(e))
  var asked = referenceLib.decideReferenceRequest(queryOf(e))
  if (asked.errors.length) badRequest(asked.errors)

  if (asked.collection !== "currency") {
    var subject
    try {
      subject = e.app.findRecordById(asked.collection, asked.id)
    } catch (err) {
      throw new ForbiddenError("reference: no such subject in a scope you read")
    }
    var scopeId = scopeLib.asId(subject.get("scope"))
    if (!scopeLib.userInMembers(e.app, scopeId, userId)) {
      throw new ForbiddenError("reference: no such subject in a scope you read")
    }
  }

  var ref = referenceLib.subjectRef(asked.collection, asked.id)
  var facts = e.app.findRecordsByFilter(
    "facts",
    "subject_ref = {:r}",
    "key",
    200,
    0,
    { r: ref }
  )
  var plain = []
  var sourceById = {}
  for (var i = 0; i < facts.length; i++) {
    var fact = facts[i]
    var ids = scopeLib.asIdList(fact.get("source"))
    for (var j = 0; j < ids.length; j++) {
      if (!sourceById[ids[j]]) sourceById[ids[j]] = loadSource(e.app, ids[j])
    }
    plain.push({
      key: fact.get("key"),
      value: packLib.recordValue(fact, "value"),
      observed_on: fact.get("observed_on"),
      confidence: fact.get("confidence"),
      source: ids,
    })
  }
  return e.json(200, {
    subject_ref: ref,
    facts: referenceLib.projectFacts(plain, sourceById),
  })
}

function loadSource(app, id) {
  try {
    var row = app.findRecordById("sources", id)
    return {
      name: row.get("name"),
      url: row.get("url"),
      license: row.get("license"),
      license_url: row.get("license_url"),
      attribution: row.get("attribution"),
    }
  } catch (err) {
    return null
  }
}

/** The query bag of a GET event. */

module.exports = {
  getReference: getReference,
  loadSource: loadSource,
}
