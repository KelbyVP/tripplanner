/**
 * Idempotent traveler, Scope A, personal home scope, and 4-word invite provisioner.
 *
 * Connects via `connectAdmin` (refusing the Health Tracker port) and ensures
 * every named traveler holds a `users` row, a dedicated personal home scope,
 * `Scope A` membership, a `travelers` row, and one unredeemed 4-word invite.
 */
import { randomBytes, randomInt } from "node:crypto"
import { readFileSync } from "node:fs"
import { createRequire } from "node:module"
import { join } from "node:path"
import { ESCAPE_PARTY_NATIONALITY, USERS } from "../../kit/data/trips/reference-trip-data.js"
import { runCli } from "./artwork-cli-bootstrap.mjs"
import { connectAdmin, isHealthTrackerUrl } from "./lib/pb-connect.mjs"
import { repoRoot } from "./lib/repo-root.mjs"

const require = createRequire(import.meta.url)
const root = repoRoot()
const inviteLib = require(join(root, "host/pb_hooks/routes/invite_lib.js"))
const inviteWords = require(join(root, "host/pb_hooks/invite_words.js"))

export function defaultTravelersSpec() {
  return USERS.map((u, idx) => ({
    email: u.email,
    display_name: u.displayName,
    nationality: ESCAPE_PARTY_NATIONALITY,
    owner: idx === 0,
    editor: true,
  }))
}

export function parseProvisionArgs(argv = []) {
  const out = { scopeLabel: "Scope A", specPath: "", dryRun: false }
  for (let i = 0; i < argv.length; i++) {
    const a = argv[i]
    if (a === "--dry-run") out.dryRun = true
    else if (a === "--scope-label" && argv[i + 1]) out.scopeLabel = String(argv[++i])
    else if (a === "--spec" && argv[i + 1]) out.specPath = String(argv[++i])
  }
  return out
}

function uniqueIds(list) {
  return [...new Set(list.filter(Boolean))]
}

export function drawUniqueCode(takenSet, rand = (n) => randomInt(n)) {
  for (let attempt = 0; attempt < 8; attempt++) {
    const code = inviteLib.mintCode(inviteWords.INVITE_WORDS, rand)
    if (!takenSet.has(code)) {
      takenSet.add(code)
      return code
    }
  }
  throw new Error("provision-travelers: could not mint a unique 4-word invite code")
}

export async function provisionTravelers(opts = {}) {
  const env = opts.env || process.env
  if (env.TP_URL && isHealthTrackerUrl(env.TP_URL)) {
    throw new Error("refusing Health Tracker port")
  }
  const spec =
    opts.travelersSpec ||
    (opts.specPath ? JSON.parse(readFileSync(opts.specPath, "utf8")) : defaultTravelersSpec())
  const scopeLabel = String(opts.scopeLabel || "Scope A").trim()
  if (opts.dryRun) {
    return { ok: true, dryRun: true, scopeLabel, count: spec.length }
  }

  const connect = opts.connect || connectAdmin
  const pb = opts.pb || (await connect(env))
  const users = await pb.collection("users").getFullList()
  const scopes = await pb.collection("scopes").getFullList()
  const travelers = await pb.collection("travelers").getFullList()
  const invites = await pb.collection("invites").getFullList()
  const takenCodes = new Set(invites.map((r) => String(r.code)))

  const resolvedUsers = []
  for (const item of spec) {
    const email = String(item.email).trim().toLowerCase()
    const displayName = String(item.display_name || email.split("@")[0])
    let user = users.find((u) => String(u.email).toLowerCase() === email)
    if (!user) {
      const pw = randomBytes(24).toString("base64url")
      user = await pb.collection("users").create({
        email,
        password: pw,
        passwordConfirm: pw,
        emailVisibility: true,
        verified: true,
        display_name: displayName,
      })
      users.push(user)
    }
    resolvedUsers.push({ item, user, displayName })
  }

  const ownerIds = resolvedUsers.filter((r) => r.item.owner).map((r) => r.user.id)
  const primaryOwner = ownerIds[0] || resolvedUsers[0].user.id
  const allMemberIds = resolvedUsers.map((r) => r.user.id)
  const editorIds = uniqueIds([
    ...ownerIds,
    primaryOwner,
    ...resolvedUsers.filter((r) => r.item.editor !== false).map((r) => r.user.id),
  ])

  let scopeA = scopes.find((s) => s.label === scopeLabel)
  if (!scopeA) {
    scopeA = await pb.collection("scopes").create({
      label: scopeLabel,
      owners: uniqueIds([primaryOwner, ...ownerIds]),
      editors: editorIds,
      members: uniqueIds([...editorIds, ...allMemberIds]),
      enabled_modules: ["timeline", "prepare", "money", "pack", "intown", "memories"],
    })
    scopes.push(scopeA)
  } else {
    scopeA = await pb.collection("scopes").update(scopeA.id, {
      owners: uniqueIds([...scopeA.owners, primaryOwner, ...ownerIds]),
      editors: uniqueIds([...scopeA.editors, ...editorIds]),
      members: uniqueIds([...scopeA.members, ...allMemberIds]),
    })
  }

  const provisioned = []
  for (const { item, user, displayName } of resolvedUsers) {
    const homeLabel = `${displayName} Personal`
    let homeScope = scopes.find((s) => s.label === homeLabel && s.owners.includes(user.id))
    if (!homeScope) {
      homeScope = await pb.collection("scopes").create({
        label: homeLabel,
        owners: [user.id],
        editors: [user.id],
        members: [user.id],
      })
      scopes.push(homeScope)
    }

    let trav = travelers.find((t) => t.scope === scopeA.id && t.user === user.id)
    if (!trav) {
      trav = await pb.collection("travelers").create({
        scope: scopeA.id,
        created_by: primaryOwner,
        user: user.id,
        display_name: displayName,
        nationality: item.nationality || "US",
      })
      travelers.push(trav)
    }

    let invite = invites.find((inv) => inv.user === user.id && !inv.redeemed)
    if (!invite) {
      invite = await pb.collection("invites").create({
        code: drawUniqueCode(takenCodes),
        user: user.id,
        home_scope: homeScope.id,
        granted_scopes: [scopeA.id],
        redeemed: false,
        created_by: primaryOwner,
      })
      invites.push(invite)
    }

    provisioned.push({
      email: user.email,
      user: user.id,
      traveler: trav.id,
      home_scope: homeScope.id,
      code: invite.code,
    })
  }

  return { ok: true, scopeA: scopeA.id, travelers: provisioned }
}

export async function runProvisionCli(argv = process.argv.slice(2), seams = {}) {
  const flags = parseProvisionArgs(argv)
  const res = await provisionTravelers({ ...flags, ...seams })
  const output = seams.output || ((s) => process.stdout.write(s))
  output(JSON.stringify(res) + "\n")
  return res
}

runCli(import.meta.url, runProvisionCli)
