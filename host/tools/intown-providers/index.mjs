/**
 * In-town reason provider registry (Brief 20 / PR 6).
 */
import { makeRegistry, providerSignature } from "../provider-registry.mjs"
import * as fake from "./fake.mjs"
import * as spacexai from "./spacexai.mjs"

const registry = makeRegistry({
  providers: {
    fake: fake.generate,
    spacexai: spacexai.generate,
  },
})

export const getProvider = registry.getProvider

export { providerSignature }
