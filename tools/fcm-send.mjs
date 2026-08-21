/**
 * FCM HTTP v1 sender (Node). Used by verify dry-run and ops.
 * Never put document names or expiry dates in the payload.
 *
 * Env:
 *   FCM_SERVICE_ACCOUNT_PATH  path to service-account JSON
 *   FCM_DEVICE_TOKEN          device registration token
 */
import { readFileSync, existsSync } from "node:fs"
import { createSign } from "node:crypto"

/** Lock-screen safe copy for every source (Brief 03). */
export const FCM_GENERIC_COPY = "Something needs your attention"

function b64url(input) {
  return Buffer.from(input)
    .toString("base64")
    .replace(/=/g, "")
    .replace(/\+/g, "-")
    .replace(/\//g, "_")
}

function loadSa(path) {
  if (!path || !existsSync(path)) return null
  return JSON.parse(readFileSync(path, "utf8"))
}

async function getAccessToken(sa) {
  const now = Math.floor(Date.now() / 1000)
  const header = b64url(JSON.stringify({ alg: "RS256", typ: "JWT" }))
  const claim = b64url(
    JSON.stringify({
      iss: sa.client_email,
      scope: "https://www.googleapis.com/auth/firebase.messaging",
      aud: "https://oauth2.googleapis.com/token",
      iat: now,
      exp: now + 3600,
    })
  )
  const unsigned = `${header}.${claim}`
  const sign = createSign("RSA-SHA256")
  sign.update(unsigned)
  const sig = sign.sign(sa.private_key, "base64")
    .replace(/=/g, "")
    .replace(/\+/g, "-")
    .replace(/\//g, "_")
  const jwt = `${unsigned}.${sig}`

  const body = new URLSearchParams({
    grant_type: "urn:ietf:params:oauth:grant-type:jwt-bearer",
    assertion: jwt,
  })
  const res = await fetch("https://oauth2.googleapis.com/token", {
    method: "POST",
    headers: { "Content-Type": "application/x-www-form-urlencoded" },
    body,
  })
  const json = await res.json()
  if (!res.ok) throw new Error(`token: ${JSON.stringify(json)}`)
  return json.access_token
}

export async function sendFcm({ serviceAccountPath, deviceToken, title, body }) {
  const sa = loadSa(serviceAccountPath)
  if (!sa) {
    return { outcome: "dry_run", detail: "no service account file" }
  }
  if (!deviceToken) {
    return { outcome: "skipped", detail: "no device token" }
  }

  const access = await getAccessToken(sa)
  const projectId = sa.project_id
  const url = `https://fcm.googleapis.com/v1/projects/${projectId}/messages:send`
  // Lock-screen safe: no document names, no dates, no private module.
  const payload = {
    message: {
      token: deviceToken,
      notification: {
        // title===body locked: lock-screen must stay generic non-PII for every source.
        title: title || FCM_GENERIC_COPY,
        body: body || FCM_GENERIC_COPY,
      },
      data: {
        kind: "reminder",
      },
      android: {
        priority: "HIGH",
      },
    },
  }

  const res = await fetch(url, {
    method: "POST",
    headers: {
      Authorization: `Bearer ${access}`,
      "Content-Type": "application/json",
    },
    body: JSON.stringify(payload),
  })
  const text = await res.text()
  if (!res.ok) {
    return { outcome: "failed", detail: text.slice(0, 500) }
  }
  return { outcome: "sent", detail: text.slice(0, 200) }
}

export function isMainModule(argv = process.argv) {
  return Boolean(argv[1] && String(argv[1]).includes("fcm-send"))
}

export function runCli(env = process.env, send = sendFcm) {
  const saPath = env.FCM_SERVICE_ACCOUNT_PATH
  const token = env.FCM_DEVICE_TOKEN
  return send({
    serviceAccountPath: saPath,
    deviceToken: token,
    title: FCM_GENERIC_COPY,
    body: FCM_GENERIC_COPY,
  })
    .then((r) => {
      console.log(JSON.stringify(r))
      process.exit(r.outcome === "failed" ? 1 : 0)
    })
    .catch((e) => {
      console.error(e)
      process.exit(1)
    })
}

if (isMainModule()) {
  runCli()
}
