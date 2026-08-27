/**
 * Walk provider registry.
 * An unknown id returns a named error and does not throw.
 *
 * The ladder and the signature rule live once, in host/tools/provider-registry.mjs.
 * What is walk's is this table: the deterministic fake every worker test drives,
 * `geodesic` - the derivation that answers these minutes now - and
 * `ollama-local`, the local model that answered them first. Asking for a
 * provider that is not here fails closed rather than falling back to one, so a
 * typo can never quietly fill the queue with test minutes.
 *
 * `geodesic` is the source of truth, and it is what the worker defaults to
 * (walk-worker-lib.mjs parseWalkWorkerFlags). `ollama-local` is kept as a second
 * opinion, not as a fallback: it is a working adapter and a useful sanity
 * check, but its answers moved 2.7x with the seed alone, so nothing selects it
 * unless a person types --provider ollama-local.
 */
import { makeRegistry, providerSignature } from "../provider-registry.mjs"
import * as fake from "./fake.mjs"
import * as geodesic from "./geodesic.mjs"
import * as ollama from "./ollama-local.mjs"

const registry = makeRegistry({
  providers: {
    fake: fake.generate,
    geodesic: geodesic.generate,
    "ollama-local": ollama.generate,
  },
})

export const getProvider = registry.getProvider

export { providerSignature }
