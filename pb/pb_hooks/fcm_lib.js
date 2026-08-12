/// <reference path="../pb_data/types.d.ts" />
/**
 * FCM helpers for PocketBase JSVM.
 * Full HTTP v1 send runs in tools/fcm-send.mjs (Node + service account).
 * Hooks never embed document names or expiry dates in notice text.
 */

function readServiceAccount() {
  var path =
    $os.getenv("FCM_SERVICE_ACCOUNT_PATH") ||
    "Z:\\Dad\\Coding\\TripPlanner\\pb\\firebase-service-account.json"
  try {
    var raw = $os.readFile(path)
    return JSON.parse(String(raw))
  } catch (err) {
    return null
  }
}

/**
 * In-hook send: dry_run unless a worker has already sent.
 * Prefer Node tools/fcm-send.mjs for real delivery.
 */
function sendNotice(token, title, body) {
  var sa = readServiceAccount()
  if (!sa) {
    return {
      ok: true,
      outcome: "dry_run",
      detail: "no service account on server; use tools/fcm-send.mjs",
    }
  }
  if (!token) {
    return { ok: false, outcome: "skipped", detail: "empty token" }
  }
  // JSVM path does not mint Google OAuth JWTs; log and dry_run so tasks still
  // progress and notice_log records the attempt. Node worker does real send.
  return {
    ok: true,
    outcome: "dry_run",
    detail: "service account present; send via Node fcm-send.mjs for live FCM",
  }
}

module.exports = {
  readServiceAccount: readServiceAccount,
  sendNotice: sendNotice,
}
