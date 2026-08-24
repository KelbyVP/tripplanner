/**
 * Walk provider registry.
 * An unknown id returns a named error and does not throw.
 *
 * The ladder and the signature rule live once, in tools/provider-registry.mjs.
 * What is walk's is this table: the deterministic fake every worker test drives,
 * and `ollama-local` - the local model that actually knows how far a pier is
 * from a town centre. Asking for a provider that is not here fails closed
 * rather than falling back to one, so a typo can never quietly fill the queue
 * with test minutes.
 */
import { makeRegistry, providerSignature } from "../provider-registry.mjs"
import * as fake from "./fake.mjs"
import * as ollama from "./ollama-local.mjs"

const registry = makeRegistry({
  providers: {
    fake: fake.generate,
    "ollama-local": ollama.generate,
  },
})

export const getProvider = registry.getProvider

export { providerSignature }
