/**
 * Finish FCM setup after Firebase is attached to the GCP project.
 *
 * Polls addFirebase until Google accepts the project (ToS / first console visit).
 * Then verifies FCM API with the service account and prints deliver readiness.
 *
 * Env:
 *   FCM_SERVICE_ACCOUNT_PATH  default: host/firebase-service-account.json
 *   FIREBASE_PROJECT_ID       default: tripplanner-kelby
 *   POLL_SECONDS              default: 15
 *   POLL_MAX                  default: 40  (~10 min)
 */
import { createRequire } from "node:module"
import { existsSync, readFileSync, writeFileSync } from "node:fs"
import { join, dirname } from "node:path"
import { fileURLToPath } from "node:url"
import { sendFcm, FCM_GENERIC_COPY } from "./fcm-send.mjs"
import { repoRoot } from "./lib/repo-root.mjs"

const require = createRequire(import.meta.url)
const { getAccessToken } = require("firebase-host/tools/lib/auth.js")
const { configstore } = require("firebase-host/tools/lib/configstore.js")

const root = repoRoot()
const projectId = process.env.FIREBASE_PROJECT_ID || "tripplanner-kelby"
const saPath =
  process.env.FCM_SERVICE_ACCOUNT_PATH ||
  join(root, "host", "firebase-service-account.json")
const pollSec = Number(process.env.POLL_SECONDS || 15)
const pollMax = Number(process.env.POLL_MAX || 40)

const tokens = configstore.get("tokens")
if (!tokens?.refresh_token) {
  console.error("No Firebase CLI login. Run: node host/tools/firebase-login-local.mjs")
  process.exit(2)
}

async function accessToken() {
  const at = await getAccessToken(tokens.refresh_token, [
    "https://www.googleapis.com/auth/cloud-platform",
    "https://www.googleapis.com/auth/firebase",
  ])
  return at.access_token
}

async function api(method, url, body, token) {
  const res = await fetch(url, {
    method,
    headers: {
      Authorization: `Bearer ${token}`,
      "Content-Type": "application/json",
    },
    body: body ? JSON.stringify(body) : undefined,
  })
  const text = await res.text()
  let json
  try {
    json = JSON.parse(text)
  } catch {
    json = { raw: text.slice(0, 400) }
  }
  return { status: res.status, json }
}

async function addFirebase(token) {
  return api(
    "POST",
    `https://firebase.googleapis.com/v1beta1/projects/${projectId}:addFirebase`,
    {},
    token
  )
}

async function getFirebase(token) {
  return api(
    "GET",
    `https://firebase.googleapis.com/v1beta1/projects/${projectId}`,
    null,
    token
  )
}

console.log(JSON.stringify({ projectId, saPath, saExists: existsSync(saPath) }))

let token = await accessToken()
let attached = false

for (let i = 0; i < pollMax; i++) {
  token = await accessToken()
  const get = await getFirebase(token)
  if (get.status === 200 && get.json?.projectId) {
    console.log("Firebase project already attached")
    attached = true
    break
  }
  const add = await addFirebase(token)
  console.log(
    `poll ${i + 1}/${pollMax} addFirebase=${add.status} get=${get.status} ${
      add.json?.error?.message || get.json?.error?.message || "ok"
    }`
  )
  if (add.status === 200 || add.status === 409) {
    // 409 = already exists
    attached = true
    break
  }
  // Long-running op?
  if (add.json?.name && String(add.json.name).includes("operations/")) {
    console.log("operation started", add.json.name)
    for (let j = 0; j < 30; j++) {
      await new Promise((r) => setTimeout(r, 2000))
      const op = await api(
        "GET",
        `https://firebase.googleapis.com/v1beta1/${add.json.name}`,
        null,
        token
      )
      if (op.json?.done) {
        console.log("operation done", JSON.stringify(op.json).slice(0, 300))
        attached = !op.json.error
        break
      }
    }
    if (attached) break
  }
  await new Promise((r) => setTimeout(r, pollSec * 1000))
}

if (!attached) {
  console.log(
    JSON.stringify({
      ok: false,
      reason:
        "addFirebase still denied. Open https://console.firebase.google.com/ and add Firebase to project tripplanner-kelby (complete Google passkey if prompted). Then re-run this script.",
      console:
        "https://console.firebase.google.com/project/tripplanner-kelby/overview",
    })
  )
  process.exit(1)
}

// Ensure Android + Web apps exist (for future token registration)
token = await accessToken()
const android = await api(
  "POST",
  `https://firebase.googleapis.com/v1beta1/projects/${projectId}/androidApps`,
  {
    displayName: "TripPlanner",
    packageName: "com.tripplanner.app",
  },
  token
)
console.log("androidApp", android.status, JSON.stringify(android.json).slice(0, 300))

const web = await api(
  "POST",
  `https://firebase.googleapis.com/v1beta1/projects/${projectId}/webApps`,
  { displayName: "TripPlanner Web" },
  token
)
console.log("webApp", web.status, JSON.stringify(web.json).slice(0, 300))

// Probe FCM: fake token should be INVALID_ARGUMENT / NOT_FOUND, not PERMISSION_DENIED
const probe = await sendFcm({
  serviceAccountPath: saPath,
  deviceToken: "probe-token-not-a-real-device",
  title: FCM_GENERIC_COPY,
  body: FCM_GENERIC_COPY,
})
console.log("fcm_probe", probe)

const ok =
  probe.outcome === "failed" &&
  !String(probe.detail || "").includes("PERMISSION_DENIED") &&
  !String(probe.detail || "").includes("Permission 'cloudmessaging")

const statusPath = join(root, "host/tools", "_fcm-status.json")
writeFileSync(
  statusPath,
  JSON.stringify(
    {
      ok,
      projectId,
      saPath,
      probe,
      at: new Date().toISOString(),
    },
    null,
    2
  )
)

console.log(
  JSON.stringify({
    ok,
    projectId,
    next: ok
      ? "Register a device push token into push_tokens, then run host/tools/deliver-notices.mjs"
      : "FCM still blocked; check IAM and Firebase attachment",
  })
)
process.exit(ok ? 0 : 1)
