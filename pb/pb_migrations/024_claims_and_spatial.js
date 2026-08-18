/// <reference path="../pb_data/types.d.ts" />
/**
 * Add claims, ships, decks, and cabins at T5. Add facts.rule_version and
 * facts.derivation. Raise facts.source maxSelect to 20. Skip a name that
 * already exists so a clean replay does not call define() twice.
 *
 * Down removes the two field ids only. It does not delete the four
 * collections and it does not lower maxSelect.
 */

var RULE_ID = "text024rulever"
var DERIV_ID = "json024deriv"

function hasField(col, name) {
  try {
    var f = col.fields.getByName(name)
    return !!f
  } catch (err) {
    return false
  }
}

function addIfMissing(col, name, field) {
  if (hasField(col, name)) return false
  col.fields.add(field)
  return true
}

migrate((app) => {
  try {
    app.findCollectionByNameOrId("ships")
    /* already present */
  } catch (err) {
    var { define, rel } = require(`${__hooks}/collection_rules.js`)
    var users = app.findCollectionByNameOrId("users")
    var scopes = app.findCollectionByNameOrId("scopes")
    var sources = app.findCollectionByNameOrId("sources")

    var shipsId = define(app, users, scopes, "ships", "T5", [
      { type: "text", name: "code", required: true, max: 32 },
      { type: "text", name: "name", required: true, max: 120 },
    ], {
      migration: "024",
      indexes: ["CREATE UNIQUE INDEX idx_ships_code ON ships (code)"],
    })

    var decksId = define(app, users, scopes, "decks", "T5", [
      rel("ship", shipsId, { required: true, onDelete: "block" }),
      { type: "text", name: "code", required: true, max: 16 },
      { type: "text", name: "name", required: false, max: 80 },
    ], {
      migration: "024",
      indexes: ["CREATE UNIQUE INDEX idx_decks_ship_code ON decks (ship, code)"],
    })

    define(app, users, scopes, "cabins", "T5", [
      rel("deck", decksId, { required: true, onDelete: "block" }),
      { type: "text", name: "cabin_number", required: true, max: 16 },
    ], {
      migration: "024",
      indexes: ["CREATE UNIQUE INDEX idx_cabins_deck_number ON cabins (deck, cabin_number)"],
    })

    define(app, users, scopes, "claims", "T5", [
      { type: "text", name: "subject_ref", required: true, max: 200 },
      { type: "text", name: "key", required: true, max: 120 },
      { type: "json", name: "value", required: false },
      rel("source", sources.id, { required: true, onDelete: "block" }),
      { type: "date", name: "observed_on", required: false },
      { type: "number", name: "confidence", required: false },
      { type: "text", name: "extractor_version", required: true, max: 40 },
      {
        type: "select",
        name: "status",
        required: true,
        maxSelect: 1,
        values: ["current", "superseded"],
      },
    ], {
      migration: "024",
    })
  }

  var facts = app.findCollectionByNameOrId("facts")
  var dirty = false
  if (addIfMissing(
    facts,
    "rule_version",
    new TextField({ id: RULE_ID, name: "rule_version", required: true, max: 40 })
  )) {
    dirty = true
  }
  if (addIfMissing(
    facts,
    "derivation",
    new JSONField({ id: DERIV_ID, name: "derivation" })
  )) {
    dirty = true
  }
  var src = null
  try {
    src = facts.fields.getByName("source")
  } catch (err) {
    src = null
  }
  if (src && src.maxSelect < 20) {
    src.maxSelect = 20
    dirty = true
  }
  if (dirty) app.save(facts)
}, (app) => {
  var facts = app.findCollectionByNameOrId("facts")
  var ids = [RULE_ID, DERIV_ID]
  for (var i = 0; i < ids.length; i++) {
    try {
      facts.fields.removeById(ids[i])
    } catch (err) {
      /* field may belong to define() */
    }
  }
  app.save(facts)
})
