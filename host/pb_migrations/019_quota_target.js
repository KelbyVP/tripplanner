/// <reference path="../pb_data/types.d.ts" />
/**
 * 019: quota_targets.target becomes a structured expression (gap C36).
 *
 * WHY THE NUMBER GOES AWAY RATHER THAN GAINING A SIBLING
 * -----------------------------------------------------
 * A quota that can only be a constant cannot say "one per formal night" or
 * "two, plus one per three port days", which is what a packing quota is. TDD
 * §5 Plane 7 requires the field to become a structured expression BEFORE the
 * quota engine is built.
 *
 * Keeping `target` beside `target_expr` would leave two authors of one value
 * and no rule about which wins - the exact shape this repository keeps closing
 * (the artwork/caption autodate twin, the six comparator copies). So the
 * number is BACKFILLED into the expression that yields it and then removed.
 * Nothing is lost: a row holding 3 becomes a row holding "3", which
 * quota_lib.evaluate answers 3 for.
 *
 * `target_expr` is optional at the column, on purpose and for the same reason
 * the Brief 12 ashore columns are: `after_write_lib.assertQuotaTarget` is then
 * the single author of the 400, and its message is the one a client ever sees.
 *
 * down() is a deliberate no-op. Rollback is a pb_data restore (TDD A.3), never
 * `migrate down`, and re-deriving a number from an expression that may name a
 * variable is not something a down step can honestly do.
 */
migrate(
  (app) => {
    const quota = app.findCollectionByNameOrId("quota_targets")

    quota.fields.add(
      new TextField({
        name: "target_expr",
        required: false,
        max: 200,
      })
    )
    app.save(quota)

    // PocketBase adds a text column as TEXT DEFAULT '' NOT NULL and does not
    // backfill, so every existing row would otherwise arrive with an empty
    // expression and a number that is about to be dropped.
    app
      .db()
      .newQuery(
        "UPDATE quota_targets SET target_expr = CAST(target AS TEXT) " +
          "WHERE target_expr = '' OR target_expr IS NULL"
      )
      .execute()

    quota.fields.removeByName("target")
    app.save(quota)
  },
  (app) => {
    // No-op by design; see the docblock.
  }
)
