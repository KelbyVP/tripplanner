/**
 * Caption provider registry (Brief 09).
 * An unknown id returns a named error and does not throw.
 *
 * The ladder and the signature rule live once, in host/tools/provider-registry.mjs.
 * What is caption's is this table.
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
