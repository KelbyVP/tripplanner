/**
 * Localhost Firebase/Google OAuth for CLI use.
 * Opens browser, captures redirect, stores tokens like firebase login.
 */
import { createRequire } from "node:module"
import { createServer } from "node:http"
import { parse as parseUrl } from "node:url"
import { exec } from "node:child_process"
import { writeFileSync, mkdirSync, existsSync, readFileSync } from "node:fs"
import { join, dirname } from "node:path"
import { homedir } from "node:os"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const FormData = require("form-data")
const jwt = require("jsonwebtoken")
const api = require("firebase-host/tools/lib/api.js")
const apiv2 = require("firebase-host/tools/lib/apiv2.js")
const configstore = require("firebase-host/tools/lib/configstore.js").configstore

const SCOPES = [
  "email",
  "openid",
  "https://www.googleapis.com/auth/cloudplatformprojects.readonly",
  "https://www.googleapis.com/auth/firebase",
  "https://www.googleapis.com/auth/cloud-platform",
]

const port = 9005
const callbackUrl = `http://localhost:${port}`
const nonce = String(Math.floor(Math.random() * (2 << 29) + 1))
const authUrl =
  api.authOrigin() +
  "/o/oauth2/auth?" +
  new URLSearchParams({
    client_id: api.clientId(),
    scope: SCOPES.join(" "),
    response_type: "code",
    state: nonce,
    redirect_uri: callbackUrl,
    login_hint: process.env.FIREBASE_LOGIN_HINT || "kelbyvp@gmail.com",
    prompt: "select_account",
  }).toString()

function openBrowser(url) {
  const cmd =
    process.platform === "win32"
      ? `start "" "${url}"`
      : process.platform === "darwin"
        ? `open "${url}"`
        : `xdg-open "${url}"`
  exec(cmd)
}

async function exchange(code) {
  const params = {
    code,
    client_id: api.clientId(),
    client_secret: api.clientSecret(),
    redirect_uri: callbackUrl,
    grant_type: "authorization_code",
  }
  const form = new FormData()
  for (const [k, v] of Object.entries(params)) form.append(k, v)
  const client = new apiv2.Client({ urlPrefix: api.authOrigin(), auth: false })
  const res = await client.request({
    method: "POST",
    path: "/o/oauth2/token",
    body: form,
    headers: form.getHeaders(),
    skipLog: { body: true, queryParams: true, resBody: true },
  })
  return res.body
}

const tokens = await new Promise((resolve, reject) => {
  const server = createServer(async (req, res) => {
    try {
      const q = parseUrl(req.url, true).query || {}
      if (q.state !== nonce || typeof q.code !== "string") {
        res.writeHead(400, { "Content-Type": "text/html" })
        res.end("<h1>Login failed</h1><p>Bad state/code. Close this tab.</p>")
        reject(new Error("bad oauth callback"))
        server.close()
        return
      }
      const body = await exchange(q.code)
      res.writeHead(200, { "Content-Type": "text/html" })
      res.end(
        "<h1>Firebase login OK</h1><p>You can close this tab and return to the terminal.</p>"
      )
      resolve(body)
      server.close()
    } catch (err) {
      res.writeHead(500, { "Content-Type": "text/html" })
      res.end("<h1>Token exchange failed</h1><pre>" + String(err) + "</pre>")
      reject(err)
      server.close()
    }
  })
  server.listen(port, () => {
    console.log("Listening on", callbackUrl)
    console.log("Opening browser for Google login...")
    console.log(authUrl)
    openBrowser(authUrl)
  })
  setTimeout(() => {
    reject(new Error("login timed out after 5 minutes"))
    server.close()
  }, 5 * 60 * 1000)
})

const user = jwt.decode(tokens.id_token, { json: true })
configstore.set("user", user)
configstore.set("tokens", tokens)
configstore.set("scopes", SCOPES)

const outDir = join(dirname(fileURLToPath(import.meta.url)))
const tokenPath = join(outDir, "_firebase-tokens.json")
writeFileSync(
  tokenPath,
  JSON.stringify(
    {
      user: { email: user?.email, name: user?.name },
      refresh_token: tokens.refresh_token ? "[set]" : null,
      access_token: tokens.access_token ? "[set]" : null,
      expires_in: tokens.expires_in,
    },
    null,
    2
  )
)

console.log(JSON.stringify({ ok: true, email: user?.email, configstore: "saved" }, null, 2))
