/**
 * The push envelope has two authors, and this is the gate that keeps them one.
 *
 * TDD 01 section 6.9 lists the envelope keys; `host/pb_hooks/shared/sync_lib.js` and
 * `host/pb_hooks/routes/routes_lib.js` READ them off the wire, and the client builds
 * them in `kvp::sync::EnvelopeKeys()` (vendored at
 * `kit/vendor/sync/src/queue.cpp`). A rename on either side is the worst kind of
 * defect this project has: it merges nothing and it looks like it worked, the
 * same shape as the caption twin whose missing autodate column survived for
 * weeks because both sides "agreed".
 *
 * So neither list is trusted. The server's is DERIVED - every `env.<key>` and
 * `envelope.<key>` the two hook files actually read - and compared to the
 * client's, total in both directions.
 *
 * The C++ side is read as text on purpose. The alternative is to run a C++
 * binary from a node test, which would make this gate depend on a configured
 * Qt kit that `tools/verify.ps1` deliberately does not have.
 */
import { test } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { join, dirname } from "node:path"
import { fileURLToPath } from "node:url"

const here = dirname(fileURLToPath(import.meta.url))
const repoRoot = join(here, "..", "..", "..")

/** Keys the hook files read off an incoming envelope. */
const SERVER_FILES = [
  "host/pb_hooks/shared/sync_lib.js",
  "host/pb_hooks/routes/sync_push_route_lib.js",
]

/**
 * Keys the wire carries that the merge itself never reads.
 *
 * `device_id` is stamped by the writer and read by the CONFLICT row, not by
 * `decideRow`; section 6.9 lists it in the envelope and the last-write-wins
 * tie-break resolves on it, so it belongs on the wire whether or not this
 * particular pair of files dereferences it.
 */
const NOT_DEREFERENCED = new Set(["device_id"])

function readText(relative) {
  return readFileSync(join(repoRoot, relative), "utf8")
}

/** `env.foo` / `envelope.foo`, with comments stripped so prose does not count. */
function serverEnvelopeKeys() {
  const found = new Set()
  for (const file of SERVER_FILES) {
    const body = readText(file)
      .replace(/\/\*[\s\S]*?\*\//g, "")
      .split("\n")
      .filter((line) => !line.trim().startsWith("*") && !line.trim().startsWith("//"))
      .join("\n")
    const re = /\b(?:env|envelope)\.([a-z_]+)\b/g
    let match
    while ((match = re.exec(body)) !== null) found.add(match[1])
  }
  for (const key of NOT_DEREFERENCED) found.add(key)
  return [...found].sort()
}

/** The list `kvp::sync::EnvelopeKeys()` returns, read out of the vendored copy. */
function clientEnvelopeKeys() {
  const body = readText("kit/vendor/sync/src/queue.cpp")
  const start = body.indexOf("QStringList EnvelopeKeys()")
  assert.notEqual(start, -1, "EnvelopeKeys() is not in the vendored queue")
  const end = body.indexOf("}", start)
  const found = [...body.slice(start, end).matchAll(/QStringLiteral\("([a-z_]+)"\)/g)].map(
    (m) => m[1]
  )
  return found.sort()
}

test("the client builds exactly the envelope keys the server reads", () => {
  assert.deepEqual(clientEnvelopeKeys(), serverEnvelopeKeys())
})

test("the envelope is the seven keys section 6.9 lists", () => {
  assert.deepEqual(clientEnvelopeKeys(),
    ["base_rev", "changed", "deleted", "device_id", "updated_at", "user_id", "uuid"])
})

test("every changed field carries both halves a three-way merge needs", () => {
  // `decideField` reads `entry.base` and `entry.value`; a client that sent only
  // the new value could not be merged at all, only applied over the top.
  const server = readText("host/pb_hooks/shared/sync_lib.js")
  assert.match(server, /entry\.base/)
  assert.match(server, /entry\.value/)
  const client = readText("kit/vendor/sync/src/queue.cpp")
  assert.match(client, /QStringLiteral\("base"\)/)
  assert.match(client, /QStringLiteral\("value"\)/)
})

test("the outcomes the client treats as merged are outcomes the server emits", () => {
  // The queue drops an envelope on a merged outcome and HOLDS anything else, so
  // a word only one side knows silently turns a good push into a held row.
  const server = readText("host/pb_hooks/shared/sync_lib.js")
  const emitted = new Set(
    [...server.matchAll(/^var (SEQUENTIAL|INDEPENDENT|CONVERGENT|DELETE) = "([a-z]+)"/gm)].map(
      (m) => m[2]
    )
  )
  assert.equal(emitted.size, 4)
  const client = readText("kit/vendor/sync/src/queue.cpp")
  const start = client.indexOf("bool isMerged(")
  assert.notEqual(start, -1, "isMerged is not in the vendored queue")
  const merged = new Set(
    [...client.slice(start, client.indexOf("}", start)).matchAll(/QStringLiteral\("([a-z]+)"\)/g)]
      .map((m) => m[1])
  )
  assert.deepEqual([...merged].sort(), [...emitted].sort())
})

test("the conflict outcome the client marks on is the one the server returns", () => {
  const server = readText("host/pb_hooks/shared/sync_lib.js")
  assert.match(server, /^var CONFLICT = "conflict"/m)
  const client = readText("kit/vendor/sync/src/queue.cpp")
  assert.match(client, /QLatin1String\("conflict"\)/)
})

test("the response fields the client parses are the ones the route writes", () => {
  const route = readText("host/pb_hooks/routes/sync_push_route_lib.js")
  for (const key of ["uuid", "outcome", "applied", "contested"]) {
    assert.match(route, new RegExp("\\b" + key + ":"), key + " is not in the route's result line")
  }
  const client = readText("kit/vendor/sync/src/queue.cpp")
  for (const key of ["uuid", "outcome", "applied", "contested"]) {
    assert.match(client, new RegExp('QStringLiteral\\("' + key + '"\\)'),
      key + " is not parsed by the client")
  }
})
