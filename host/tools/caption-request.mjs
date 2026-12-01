/**
 * Create requested caption rows (Brief 09).
 *   node host/tools/caption-request.mjs --subject days:<id> --as <users id>
 *   node host/tools/caption-request.mjs --subject days:<id> --override "We sat on the rail."
 *   node host/tools/caption-request.mjs --trip <id> --as <users id>
 */
import { requestCaption, parseCaptionFlags } from "./caption-request-lib.mjs"
import { connectAdmin, runCli } from "./artwork-cli-bootstrap.mjs"
import { runAssetRequest } from "./lib/request-cli.mjs"

runCli(import.meta.url, () =>
  runAssetRequest({
    label: "caption-request",
    parseFlags: parseCaptionFlags,
    request: requestCaption,
    connect: connectAdmin,
    skipMark: (skip) => skip.id || skip.subject_key || "day",
  })
)
