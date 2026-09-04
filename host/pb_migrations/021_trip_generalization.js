/// <reference path="../pb_data/types.d.ts" />
/**
 * 021: the schema stops being a cruise. TDD Phase G, steps G.3, G.4 and G.5.
 *
 * The model holds no closed list of trip kinds (product-spec.md 3.1) and D14
 * makes a new kind a pack row. Four column names contradicted that outright,
 * because a name is a promise about what the column may hold:
 *
 *   days.ship_time_offset_min  -> days.segment_time_offset_min      (G.3)
 *   published_media.ship_time  -> published_media.segment_time      (G.3)
 *   memories.ship_time         -> memories.segment_time             (G.3)
 *   days.port_name             -> days.place_name                   (G.4)
 *   walks.port_name            -> walks.place_name                  (G.4)
 *   trips.ship                 -> segments.vehicle_name             (G.5)
 *
 * `segment_time` is the local clock of the conveyance you ride: ship time on a
 * ship, the airline's clock on a flight, the operator's on a train
 * (product-spec 3.1). `place_name` is the place the day is spent at, or - on a
 * day whose kind sets `is_moving` - the passage it is spent on. Neither reading
 * is new; the columns already held road-trip rows in the Phase G fixture and
 * only their names said otherwise.
 *
 * G.5 is a MOVE, not a rename. `trips.ship` put the vehicle on the trip, so a
 * trip with a sailing and a flight could name only one of them. The vehicle
 * belongs to the segment, and `segments.vehicle_name` is where it goes; the one
 * value production holds ("Norwegian Escape") is carried onto that trip's
 * segments before `trips.ship` is dropped, so nothing is lost by the removal.
 * Keeping both would leave two authors of one fact, which is the shape this
 * repository keeps closing.
 *
 * RENAME, NOT ADD-AND-BACKFILL. PocketBase renames the underlying column and
 * carries the data with it, so every existing row keeps its value and no
 * sentinel backfill is needed - unlike 012, where the column genuinely did not
 * exist before. A rename moves no rule string and no `ids_sha256`, so
 * `verify-prod.ps1` will not prove this landed: read the field names off a live
 * capture, the way the 012 run did.
 *
 * Tree-only. Applying it to :8091 is a K-4-class ops step and is Kelby's, and
 * it rides the same window as 020 (K6) - one migration wave, because a rule
 * that names a field the schema lacks fails closed and hides live rows.
 *
 * down() is a deliberate no-op. Rollback is a pb_data restore (TDD A.3).
 */
migrate(
  (app) => {
    /** Rename one field in place, carrying its data. */
    function renameField(collectionName, from, to) {
      const collection = app.findCollectionByNameOrId(collectionName)
      // `getByName` throws when the field is absent, and that throw is the
      // right answer: a rename that finds nothing means the schema this
      // migration was written against is not the schema being migrated, and
      // continuing would leave the tree and the server disagreeing about a
      // column name - the class of failure that hides live rows.
      const field = collection.fields.getByName(from)
      field.name = to
      app.save(collection)
    }

    // ---- G.3  the conveyance's clock is not a ship's clock. ---------------
    renameField("days", "ship_time_offset_min", "segment_time_offset_min")
    renameField("published_media", "ship_time", "segment_time")
    // `memories` declares the same column (002_collections.js), and the first
    // cut of this migration renamed only its `published_media` twin - the
    // client had already moved (`MemoriesDescriptor.cpp` lists
    // /api/collections/memories/records and reads `segment_time`), so every
    // memory's stamp read empty with no error. `schema_vocabulary.test.js`
    // sweeps the replayed schema now, so the next column cannot be missed by a
    // hand census the way this one was.
    renameField("memories", "ship_time", "segment_time")

    // ---- G.4  a place is not a port. --------------------------------------
    renameField("days", "port_name", "place_name")
    renameField("walks", "port_name", "place_name")

    // ---- G.5  the vehicle belongs to the segment. -------------------------
    const segments = app.findCollectionByNameOrId("segments")
    segments.fields.add(
      new TextField({
        name: "vehicle_name",
        required: false,
        max: 120,
      })
    )
    app.save(segments)

    // Carry each trip's one vehicle name onto that trip's segments before the
    // column goes. A trip with no segment row loses nothing that was ever
    // readable through a segment, and a trip with several gets the same name on
    // each - which is the honest translation of a fact that was stored once for
    // a whole trip, and is what a human corrects per segment afterwards.
    const trips = app.findCollectionByNameOrId("trips")
    const tripRows = app.findRecordsByFilter("trips", "ship != ''", "", 0, 0)
    for (const trip of tripRows) {
      const vehicle = trip.getString("ship")
      if (!vehicle) continue
      const segmentRows = app.findRecordsByFilter(
        "segments",
        "trip = {:trip}",
        "",
        0,
        0,
        { trip: trip.id }
      )
      for (const segment of segmentRows) {
        segment.set("vehicle_name", vehicle)
        app.save(segment)
      }
    }

    trips.fields.removeByName("ship")
    app.save(trips)
  },
  (app) => {
    // Development-only. Production rollback is a pb_data restore (A.3).
    function renameBack(collectionName, from, to) {
      try {
        const collection = app.findCollectionByNameOrId(collectionName)
        collection.fields.getByName(from).name = to
        app.save(collection)
      } catch (e) {}
    }
    renameBack("days", "segment_time_offset_min", "ship_time_offset_min")
    renameBack("published_media", "segment_time", "ship_time")
    renameBack("memories", "segment_time", "ship_time")
    renameBack("days", "place_name", "port_name")
    renameBack("walks", "place_name", "port_name")
    try {
      const trips = app.findCollectionByNameOrId("trips")
      trips.fields.add(new TextField({ name: "ship", required: false, max: 120 }))
      app.save(trips)
      const segments = app.findCollectionByNameOrId("segments")
      segments.fields.removeByName("vehicle_name")
      app.save(segments)
    } catch (e) {}
  }
)
