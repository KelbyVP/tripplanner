/**
 * Walk provider registry.
 * An unknown id returns a named error and does not throw.
 *
 * The ladder and the signature rule live once, in tools/provider-registry.mjs.
 * What is walk's is this table. `ollama-local` - the model that actually knows
 * how far a pier is from a town centre - joins it in the next PR; until then
 * the only answer is the deterministic fake, and asking for a provider that is
 * not here fails closed rather than falling back to one.
 */
import { makeRegistry, providerSignature } from "../provider-registry.mjs"
import * as fake from "./fake.mjs"

const registry = makeRegistry({
  providers: {
    fake: fake.generate,
  },
})

export const getProvider = registry.getProvider

export { providerSignature }
