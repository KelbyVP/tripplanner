/**
 * The one row order for the asset pipeline (defect C46).
 *
 * WHY THIS EXISTS
 * ---------------
 * `012_autodate.js` gave every collection the autodate pair and back-filled
 * `created = updated = '1970-01-01 00:00:00.000Z'` for rows that predate it,
 * because PocketBase adds an autodate column as `TEXT DEFAULT '' NOT NULL` and
 * does not back-fill. That fixes legacy-vs-new. It does NOT fix
 * legacy-vs-legacy: two rows written before the migration carry the SAME
 * instant, so a comparator that looks only at the timestamp returns 0 for every
 * such pair and V8's stable sort hands the decision to whatever order
 * PocketBase happened to return rows in.
 *
 * That is the tail of the original defect, not a new one: a stale published
 * caption can still keep its `subject_key|role` slot and the regenerated one is
 * still marked superseded, with no error. It just needs two legacy rows now
 * instead of any two rows.
 *
 * THE KEY IS `created`, NEVER `updated || created`
 * ------------------------------------------------
 * The exporter writes `status` onto the rows it publishes and supersedes, and
 * every such write bumps `updated`. Ordering on `updated` therefore orders rows
 * by when the exporter last touched them, which is a function of the previous
 * export rather than of the content -- so a republish can reorder itself.
 * `created` is the instant the row was requested and never moves.
 *
 * THE TIEBREAK IS `id`
 * --------------------
 * PocketBase ids are monotonic, so between two rows with the same `created` the
 * lexicographically greater id is the later one. It is a FINAL tiebreak only:
 * it is consulted when and only when `created` is genuinely equal, so it can
 * never reorder rows that differ in creation time.
 *
 * A MISSING `created` IS OLDEST, NOT A TIE
 * ----------------------------------------
 * A row read straight out of a legacy dir before 012 ran, or a projection that
 * dropped the field, has no recorded creation time. It normalises to the empty
 * string, which sorts before every real timestamp and before the 1970 sentinel
 * -- "we have no evidence this row is recent" is honestly oldest. It does not
 * reintroduce a tie, because the id tiebreak still runs underneath.
 */

/**
 * Both comparators read `created` and `id` DIRECTLY off their two parameters,
 * rather than through a shared `keyOf(row)` helper. That is deliberate:
 * `host/tests/schema/comparator_fields.test.js` censuses every comparator by the
 * property names it reads off its parameters, and a helper would hide both
 * field names from that scan -- the gate would then record `fields: []` and
 * silently stop checking that `created` exists on the collections these order.
 * The small repetition buys the structural check.
 */

/**
 * Queue order: oldest request first, so a worker leases the row that has been
 * waiting longest and a cap of one takes the same row on every pass instead of
 * starving one subject.
 */
export function byFifo(a, b) {
  const ac = a && a.created != null ? String(a.created) : ""
  const bc = b && b.created != null ? String(b.created) : ""
  if (ac !== bc) return ac < bc ? -1 : 1
  const ai = a && a.id != null ? String(a.id) : ""
  const bi = b && b.id != null ? String(b.id) : ""
  if (ai !== bi) return ai < bi ? -1 : 1
  return 0
}

/**
 * Publish order: newest row first, so the freshest asset takes the
 * `subject_key|role` slot and the older ones are superseded.
 */
export function byRecency(a, b) {
  const ac = a && a.created != null ? String(a.created) : ""
  const bc = b && b.created != null ? String(b.created) : ""
  if (ac !== bc) return ac < bc ? 1 : -1
  const ai = a && a.id != null ? String(a.id) : ""
  const bi = b && b.id != null ? String(b.id) : ""
  if (ai !== bi) return ai < bi ? 1 : -1
  return 0
}
