/**
 * Create requested artwork rows (Brief 08).
 *   node host/tools/artwork-request.mjs --subject days:<id> --role postcard --as <users id>
 *   node host/tools/artwork-request.mjs --trip <id> --as <users id>
 *   node host/tools/artwork-request.mjs --subject days:<id> --role postcard --retry
 */
import { requestArtwork, parseRequestFlags } from "./artwork-request-lib.mjs"
import { connectAdmin, runCli } from "./artwork-cli-bootstrap.mjs"
import { runAssetRequest } from "./lib/request-cli.mjs"

runCli(import.meta.url, () =>
  runAssetRequest({
    label: "artwork-request",
    parseFlags: parseRequestFlags,
    request: requestArtwork,
    connect: connectAdmin,
    skipMark: (skip) => skip.id || skip.dayId || skip.subject_key || "stop",
    skipSuffix: " live",
  })
)
