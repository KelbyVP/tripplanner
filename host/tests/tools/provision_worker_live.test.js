/**
 * provision-asset-worker.ps1 against a throwaway PocketBase (live).
 *
 * The real script, run the way the bootstrap runs it on the PocketBase host:
 * the request is one JSON line on stdin and the superuser login comes from a
 * secrets file on that machine. Here the file is a temp copy holding the test
 * superuser, and -Url points at the test instance.
 */
import { describe, it, before, after } from "node:test"
import assert from "node:assert/strict"
import { mkdtempSync, rmSync, writeFileSync } from "node:fs"
import { tmpdir } from "node:os"
import { join } from "node:path"
import { spawn, spawnSync } from "node:child_process"
import { createServer } from "node:http"
import { randomBytes } from "node:crypto"
import { repoRoot } from "../support/repo-root.js"
import { hasPb, authAdmin, authUser, makeStamp, errStatus } from "../support/index.js"

const script = join(repoRoot(), "host/tools/provision-asset-worker.ps1")
const URL = process.env.TP_URL

function provision(secrets, request) {
  const r = spawnSync(
    "powershell.exe",
    ["-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-File", script, "-Url", URL, "-SecretsFile", secrets],
    { encoding: "utf8", input: request + "\n" }
  )
  return { status: r.status, out: (r.stdout || "") + (r.stderr || "") }
}

const pw = () => randomBytes(32).toString("base64url")

describe("provision-asset-worker.ps1 (live)", { skip: !hasPb || process.platform !== "win32" }, () => {
  let dir
  let secrets
  let admin
  let email

  before(async () => {
    admin = await authAdmin()
    dir = mkdtempSync(join(tmpdir(), "tp-prov-"))
    secrets = join(dir, "pb-superuser.secrets.json")
    writeFileSync(secrets, JSON.stringify({ email: process.env.TP_ADMIN_EMAIL, password: process.env.TP_ADMIN_PASSWORD }))
    email = `asset-worker-${makeStamp()}@tripplanner.local`
  })

  after(() => rmSync(dir, { recursive: true, force: true }))

  async function workerRows(userId) {
    return admin.collection("asset_workers").getFullList({ filter: `user = "${userId}"` })
  }

  it("creates the account, verified, listed in asset_workers, and prints no password", async () => {
    const p = pw()
    const r = provision(secrets, JSON.stringify({ email, password: p }))
    assert.equal(r.status, 0, r.out)
    assert.equal(r.out.trim(), "PROVISIONED created " + email)
    assert.ok(!r.out.includes(p))
    const pb = await authUser(email, p)
    assert.equal(pb.authStore.record.verified, true)
    assert.equal((await workerRows(pb.authStore.record.id)).length, 1)
  })

  it("an existing account gets the new password and keeps one asset_workers row", async () => {
    const old = pw()
    assert.equal(provision(secrets, JSON.stringify({ email, password: old })).status, 0)
    const p = pw()
    const r = provision(secrets, JSON.stringify({ email, password: p }))
    assert.equal(r.status, 0, r.out)
    assert.equal(r.out.trim(), "PROVISIONED reset " + email)
    const pb = await authUser(email, p)
    assert.equal((await workerRows(pb.authStore.record.id)).length, 1)
    await assert.rejects(authUser(email, old), (e) => errStatus(e) === 400)
  })

  it("supports password_dpapi secrets and idempotent multi-scope / auto_scopes asset_workers bindings", async () => {
    const ops = join(repoRoot(), "host/tools/ops-common.ps1").replace(/'/g, "''")
    const encRes = spawnSync(
      "powershell.exe",
      [
        "-NoProfile",
        "-Command",
        `. '${ops}'; Protect-TripPlannerText -Plain '${process.env.TP_ADMIN_PASSWORD.replace(/'/g, "''")}'`,
      ],
      { encoding: "utf8" }
    )
    assert.equal(encRes.status, 0, encRes.stderr)
    const dpapiSecrets = join(dir, "pb-superuser-dpapi.secrets.json")
    writeFileSync(
      dpapiSecrets,
      JSON.stringify({
        email: process.env.TP_ADMIN_EMAIL,
        password_dpapi: encRes.stdout.trim(),
      })
    )

    const uOwner = await admin.collection("users").create({
      email: `prov-owner-${makeStamp()}@tripplanner.local`,
      password: pw(),
      passwordConfirm: "",
    }).catch(async () => {
      const p0 = pw()
      return admin.collection("users").create({
        email: `prov-owner-${makeStamp()}@tripplanner.local`,
        password: p0,
        passwordConfirm: p0,
      })
    })
    const s1 = await admin.collection("scopes").create({
      label: "Prov Scope 1",
      owners: [uOwner.id],
      editors: [uOwner.id],
      members: [uOwner.id],
    })
    const s2 = await admin.collection("scopes").create({
      label: "Prov Scope 2",
      owners: [uOwner.id],
      editors: [uOwner.id],
      members: [uOwner.id],
    })

    const scopedEmail = `asset-worker-scoped-${makeStamp()}@tripplanner.local`
    const p1 = pw()
    const r1 = provision(
      dpapiSecrets,
      JSON.stringify({ email: scopedEmail, password: p1, scopes: [s1.id, s2.id] })
    )
    assert.equal(r1.status, 0, r1.out)
    assert.equal(r1.out.trim(), "PROVISIONED created " + scopedEmail)

    // Re-running with scopes + auto_scopes succeeds idempotently when multiple scopes exist
    const r2 = provision(
      dpapiSecrets,
      JSON.stringify({ email: scopedEmail, password: p1, scope: s1.id, auto_scopes: true })
    )
    assert.equal(r2.status, 0, r2.out)
    assert.equal(r2.out.trim(), "PROVISIONED reset " + scopedEmail)

    const scopedPb = await authUser(scopedEmail, p1)
    const rows = await workerRows(scopedPb.authStore.record.id)
    const boundScopes = rows.map((x) => x.scope)
    assert.ok(boundScopes.includes(s1.id) && boundScopes.includes(s2.id))
  })

  it("refuses bad input and bad admin credentials without printing the password", async () => {
    const p = pw()
    for (const req of ["", "not json", JSON.stringify({ email: "nope", password: p }), JSON.stringify({ email, password: "short" })]) {
      const r = provision(secrets, req)
      assert.equal(r.status, 1, req + ": " + r.out)
      assert.match(r.out, /^FAIL /m)
      assert.ok(!r.out.includes(p))
    }
    const wrong = join(dir, "wrong.json")
    writeFileSync(wrong, JSON.stringify({ email: process.env.TP_ADMIN_EMAIL, password: "wrong-" + pw() }))
    const r = provision(wrong, JSON.stringify({ email, password: p }))
    assert.equal(r.status, 1, r.out)
    assert.match(r.out, /FAIL Post \/api\/collections\/_superusers\/auth-with-password returned HTTP 400/)
    assert.ok(!r.out.includes(p))
    const missing = provision(join(dir, "none.json"), JSON.stringify({ email, password: p }))
    assert.equal(missing.status, 1)
    assert.match(missing.out, /FAIL no superuser secrets file/)
  })
})

describe("provision url (no PocketBase)", { skip: process.platform !== "win32" }, () => {
  it("the url on the request wins over -Url", async () => {
    const server = createServer((req, res) => {
      res.statusCode = 400
      res.end("no")
    })
    await new Promise((resolve) => server.listen(0, "127.0.0.1", resolve))
    const port = server.address().port
    const dir = mkdtempSync(join(tmpdir(), "tp-prov-url-"))
    const secrets = join(dir, "pb-superuser.secrets.json")
    writeFileSync(secrets, JSON.stringify({ email: "admin@tripplanner.test", password: "not-the-real-one" }))
    const request = JSON.stringify({
      email: "asset-worker@tripplanner.local",
      password: pw(),
      url: "http://127.0.0.1:" + port,
    })
    // spawn, not spawnSync: the fake server has to answer while this runs.
    const r = await new Promise((resolve) => {
      const child = spawn(
        "powershell.exe",
        ["-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-File", script, "-Url", "http://127.0.0.1:1", "-SecretsFile", secrets],
        { stdio: ["pipe", "pipe", "pipe"] }
      )
      let out = ""
      child.stdout.on("data", (d) => { out += d })
      child.stderr.on("data", (d) => { out += d })
      child.on("error", (err) => resolve({ status: 1, out: String(err) }))
      child.on("close", (status) => resolve({ status, out }))
      child.stdin.write(request + "\n")
      child.stdin.end()
    })
    server.close()
    rmSync(dir, { recursive: true, force: true })
    assert.equal(r.status, 1, r.out)
    assert.match(r.out, /returned HTTP 400/)
    assert.doesNotMatch(r.out, /returned HTTP 0/)
    assert.ok(!r.out.includes("not-the-real-one"))
  })
})
