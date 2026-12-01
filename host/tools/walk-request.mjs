/**
 * Create requested walk rows.
 *   node host/tools/walk-request.mjs --subject days:<id> --as <users id>
 *   node host/tools/walk-request.mjs --trip <id> --as <users id>
 *   node host/tools/walk-request.mjs --trip <id> --limit 1
 *
 * A trip pass targets the trip's PORT days only. Embark and disembark carry a
 * country, so the engine enqueues them; this tool does not, or every pass would
 * re-create the two rows a reviewer rejected.
 */
import { requestWalk, parseWalkFlags } from "./walk-request-lib.mjs"
import { connectAdmin, runCli } from "./artwork-cli-bootstrap.mjs"
import { runAssetRequest } from "./lib/request-cli.mjs"

runCli(import.meta.url, () =>
  runAssetRequest({
    label: "walk-request",
    parseFlags: parseWalkFlags,
    request: requestWalk,
    connect: connectAdmin,
    skipMark: (skip) => skip.id || skip.subject_key,
    skipSuffix: " live",
  })
)
