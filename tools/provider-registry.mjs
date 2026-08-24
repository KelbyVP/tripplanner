/**
 * One provider-registry factory for every asset type (invariant I3).
 *
 * `artwork-providers/index.mjs` and `caption-providers/index.mjs` held the same
 * `getProvider` ladder, the same unknown-id error string and the same
 * `providerSignature`, twice. jscpd never saw it: at 23 and 20 lines both sat
 * under the gate's `--min-lines 20` floor (tools/verify.ps1). A third registry
 * for walk would have tipped all three over that floor at once, and until it
 * did, a fix to one ladder would have been invisible in the others.
 *
 * So the ladder is DATA now. A registry is a table of id -> generate, plus the
 * one shape rule every asset shares:
 *
 *   getProvider(id) -> {ok: true,  id, generate}
 *                    | {ok: false, error, id}      never a throw
 *
 * A table value that is a function IS the provider. A table value of
 * `{error: "..."}` is a provider that is NAMED but not built - artwork's
 * `flux-comfyui` - which has to answer differently from an id nobody has heard
 * of, or a typo would read as "coming soon".
 */

/**
 * Can this function be a provider's `generate`?
 *
 * A generate takes one input bag (prompt, seed, params). A zero-argument
 * function cannot read the prompt it was asked to answer, so it is not one
 * however well it happens to be named.
 */
export function providerSignature(fn) {
  return typeof fn === "function" && fn.length >= 1
}

export function makeRegistry(options) {
  const table = (options && options.providers) || {}

  function getProvider(id) {
    const key = String(id)
    // hasOwnProperty, not `table[key]`: "constructor" and "toString" are on
    // every object, and neither is a provider.
    if (Object.prototype.hasOwnProperty.call(table, key)) {
      const entry = table[key]
      if (typeof entry === "function") {
        return { ok: true, id, generate: entry }
      }
      if (entry && typeof entry.error === "string") {
        return { ok: false, error: entry.error, id }
      }
    }
    return { ok: false, error: "unknown provider: " + key, id }
  }

  return { getProvider, providerSignature }
}
