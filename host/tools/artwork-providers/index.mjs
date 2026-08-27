/**
 * Provider registry (Brief 08 K13).
 * An unknown id returns a named error and does not throw.
 *
 * The ladder and the signature rule are not artwork's: they are the same on
 * every asset registry and now live once, in host/tools/provider-registry.mjs. What
 * is artwork's is this table.
 */
import { makeRegistry, providerSignature } from "../provider-registry.mjs"
import * as fake from "./fake.mjs"
import * as sdxl from "./sdxl-comfyui.mjs"

const registry = makeRegistry({
  providers: {
    fake: fake.generate,
    "sdxl-comfyui": sdxl.generate,
    // Named, so a typo cannot pass as "coming soon", but not built.
    "flux-comfyui": { error: "provider not built" },
  },
})

export const getProvider = registry.getProvider

export { providerSignature }
