/**
 * One worker-flag parser. The flag name, the default provider, and the lease
 * window differ per asset. The loop that reads them does not.
 */
export function parseAssetWorkerFlags(argv, spec) {
  const flags = {
    [spec.maxKey]: spec.maxDefault,
    providerId: spec.providerId,
    leaseMinutes: spec.leaseDefault,
    intervalSeconds: 0,
  }
  if (spec.hold) flags.hold = false
  const args = Array.isArray(argv) ? argv : []
  for (let i = 0; i < args.length; i++) {
    if (args[i] === spec.maxFlag) flags[spec.maxKey] = Number(args[++i])
    else if (args[i] === "--provider") flags.providerId = args[++i]
    else if (args[i] === "--lease-minutes") flags.leaseMinutes = Number(args[++i])
    else if (args[i] === "--interval-seconds") flags.intervalSeconds = Number(args[++i])
    else if (spec.hold && args[i] === "--hold") flags.hold = true
  }
  if (spec.clamp) {
    const max = flags[spec.maxKey]
    if (!Number.isFinite(max) || max < 1) flags[spec.maxKey] = spec.maxDefault
    if (!Number.isFinite(flags.leaseMinutes) || flags.leaseMinutes < 1) {
      flags.leaseMinutes = spec.leaseDefault
    }
    if (!Number.isFinite(flags.intervalSeconds) || flags.intervalSeconds < 0) {
      flags.intervalSeconds = 0
    }
  }
  return flags
}
