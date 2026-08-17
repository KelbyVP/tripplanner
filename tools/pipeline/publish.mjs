/**
 * Shared bundle version and publish-set pick. Domain tools keep convert and stamp.
 */

export function nextBundleVersion(existing, todayUtc) {
  const date = todayUtc || new Date().toISOString().slice(0, 10)
  const prefix = date.replace(/-/g, ".")
  const current = existing && existing.bundle_version
  if (current && String(current).startsWith(prefix + ".")) {
    const n = parseInt(String(current).slice(prefix.length + 1), 10)
    return prefix + "." + (Number.isFinite(n) ? n + 1 : 1)
  }
  return prefix + ".1"
}

export function pickPublishSet(rows, opts) {
  const defaultRole = opts && opts.defaultRole != null ? opts.defaultRole : ""
  const list = (rows || [])
    .slice()
    .sort((a, b) =>
      String(b.updated || b.created || "").localeCompare(
        String(a.updated || a.created || "")
      )
    )
  const seen = {}
  const publish = []
  const supersede = []
  for (const row of list) {
    const k = String(row.subject_key) + "|" + String(row.role || defaultRole)
    if (!seen[k]) {
      seen[k] = row
      publish.push(row)
    } else {
      supersede.push(row)
    }
  }
  return { publish, supersede }
}
