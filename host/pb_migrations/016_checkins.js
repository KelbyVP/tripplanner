/// <reference path="../pb_data/types.d.ts" />
/**
 * Opt-in leave-by group state: the `checkins` collection (Brief 14 K2, K5-K7).
 *
 * A traveler taps `Heading back` / `At the pier` / `Still out` / `Stop sharing`
 * and the client appends one row carrying a status verb plus, optionally, a
 * COPY of the slack number Brief 13 already computed on that phone. Every
 * member of the scope reads one composed line per author.
 *
 * T2, not T1: create by any scope member (a traveler is not an editor), read by
 * every member, and update/delete by the author alone. T4 would hide the row
 * from the very people the card exists for.
 *
 * WHAT IS NOT HERE IS THE POINT (K5). There is no `lat`, no `lon`, no `coords`,
 * no `geoPoint`, no route `line`, no `name` and no `ship_time` column. A
 * position cannot be stored because there is nowhere to put one, which is a
 * stronger guarantee than any rule string or hook. `checkin_lib.decideCheckinBody`
 * rejects a position-shaped body key on top of that, so a client that tries
 * fails loudly rather than having its key silently dropped - a guard, never the
 * defence.
 *
 * Age is PocketBase `created`, appended by define()'s timestampFields(). It is
 * never hand-written here: a hand-written autodate pair on one collection is
 * exactly what produced the caption republish defect.
 *
 * Both indexes are NON-unique on purpose (K6). The feed is append-only and the
 * latest `created` per `created_by` wins, so a unique key on
 * (created_by, created) would refuse a second tap inside the same millisecond -
 * an append-only table that can refuse an append. `(trip, created)` serves the
 * list the client asks for; `(created_by, created)` serves latest-per-author.
 *
 * `checkins` is deliberately NOT in PARENT_OF (K3). It names its own scope, so
 * a couple-scope share and a Scope A share are both legal writes; copying scope
 * down from `trip` would force every check-in onto Scope A. The integrity check
 * is catalog.AFTER_WRITE.checkins -> assertCheckinRefs, on the model hook.
 */
migrate((app) => {
  const { define, rel } = require(`${__hooks}/collection_rules.js`)
  const users = app.findCollectionByNameOrId("users")
  const scopes = app.findCollectionByNameOrId("scopes")
  const trips = app.findCollectionByNameOrId("trips")
  const days = app.findCollectionByNameOrId("days")

  define(app, users, scopes, "checkins", "T2", [
    {
      type: "select",
      name: "status",
      required: true,
      maxSelect: 1,
      values: ["still_out", "heading_back", "at_pier", "stopped"],
    },
    // K8: a copy of the tap-time slack, not a live figure. Missing is legal -
    // a traveler with no leave-by answer yet still gets to say where they are
    // in the sequence.
    { type: "number", name: "slack_minutes", required: false },
    rel("trip", trips.id, { required: true }),
    // Optional: the first tap of a voyage may land before the client has
    // resolved a day id. assertCheckinRefs still refuses a day from another
    // trip.
    rel("day", days.id, { required: false }),
  ], {
    indexes: [
      "CREATE INDEX idx_checkins_trip_created ON checkins (trip, created)",
      "CREATE INDEX idx_checkins_author_created ON checkins (created_by, created)",
    ],
    migration: "016_checkins.js",
  })
}, (app) => {
  try { app.delete(app.findCollectionByNameOrId("checkins")) } catch (e) {}
})
