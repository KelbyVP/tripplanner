/**
 * Unit tests for host/tools/text-fallback.mjs 4-step text compute ladder:
 * 1. Local Ollama -> 2. PocketBase pack/facts -> 3. Gemini subscription quota
 * (allowPaidOverage=false, zero retry on 429, persistent monthly ledger) -> 4. cached facts.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs"
import { tmpdir } from "node:os"
import { join } from "node:path"
import {
  parseCliArgs,
  readGeminiApiKey,
  readLedger,
  runTextFallback,
  runTextFallbackCli,
} from "../../tools/text-fallback.mjs"

describe("text-fallback 4-step ladder & subscription quota lock", () => {
  it("resolves Step 1 via local Ollama when awake", async () => {
    const out = await runTextFallback(
      { place_name: "Halifax", country: "Canada", question: "Best pier walk?" },
      {
        mode: "ask",
        ollamaUrl: "http://127.0.0.1:11434",
        fetchImpl: async (url) => {
          assert.match(String(url), /11434\/api\/generate/)
          return {
            ok: true,
            status: 200,
            json: async () => ({ response: "Walk the Halifax boardwalk from Pier 21." }),
          }
        },
      }
    )
    assert.equal(out.source, "ollama_local")
    assert.equal(out.step, 1)
    assert.match(out.answer, /Pier 21/)
  })

  it("falls through to Step 2 PocketBase deterministic route when Ollama is asleep", async () => {
    const out = await runTextFallback(
      { place_name: "Halifax", country: "Canada", question: "What currency?" },
      {
        mode: "ask",
        ollamaUrl: "http://127.0.0.1:11434",
        serverUrl: "http://127.0.0.1:18091",
        authToken: "pb-jwt",
        deviceId: "dev1",
        fetchImpl: async (url, init) => {
          if (String(url).includes("11434")) throw new Error("ECONNREFUSED")
          assert.match(String(url), /\/api\/tp\/ask$/)
          assert.equal(init.headers["X-TP-Device"], "dev1")
          return {
            ok: true,
            status: 200,
            json: async () => ({ answer: "Carry CAD small notes in Halifax." }),
          }
        },
      }
    )
    assert.equal(out.source, "server_pack_facts")
    assert.equal(out.step, 2)
    assert.match(out.answer, /CAD/)
  })

  it("uses Step 3 Gemini within subscription quota, persists ledger, and stops immediately on 429 or cap", async () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-gemini-ledger-"))
    const ledgerPath = join(dir, "ledger.json")
    const secretsPath = join(dir, "pb-gemini.secrets.json")
    writeFileSync(secretsPath, JSON.stringify({ api_key: "gemini-sub-key" }))

    try {
      assert.equal(readGeminiApiKey({}, secretsPath), "gemini-sub-key")
      assert.equal(readGeminiApiKey({ TP_GEMINI_API_KEY: "env-key" }, secretsPath), "env-key")
      assert.equal(readGeminiApiKey({}, join(dir, "missing.json")), "")

      let geminiCalls = 0
      const okOut = await runTextFallback(
        { date: "2026-09-28", place_name: "Halifax", country: "Canada", photo_count: 6 },
        {
          mode: "journal",
          secretsPath,
          ledgerPath,
          now: "2026-10-05T12:00:00Z",
          fetchImpl: async (url, init) => {
            geminiCalls++
            assert.match(String(url), /generativelanguage\.googleapis\.com/)
            assert.equal(init.headers["x-goog-api-key"], "gemini-sub-key")
            return {
              ok: true,
              status: 200,
              json: async () => ({
                candidates: [{ content: { parts: [{ text: "We explored Halifax harbour." }] } }],
                usageMetadata: { totalTokenCount: 250 },
              }),
            }
          },
        }
      )
      assert.equal(geminiCalls, 1)
      assert.equal(okOut.source, "gemini_subscription_quota")
      assert.equal(okOut.step, 3)
      const savedLedger = readLedger(ledgerPath)
      assert.equal(savedLedger.requests, 1)
      assert.equal(savedLedger.tokens, 250)
      assert.equal(savedLedger.allowPaidOverage, false)

      // Hard-refuses allowPaidOverage=true without calling Gemini and falls back to Step 4
      const overageBlocked = await runTextFallback(
        { place_name: "Halifax", country: "Canada", question: "Currency?" },
        {
          mode: "ask",
          secretsPath,
          ledgerPath,
          allowPaidOverage: true,
          now: "2026-10-05T12:01:00Z",
          fetchImpl: async () => {
            throw new Error("Gemini must not be called when allowPaidOverage=true")
          },
        }
      )
      assert.equal(overageBlocked.source, "cached_facts")
      assert.equal(overageBlocked.step, 4)

      // HTTP 429 records rateLimited429 and falls back immediately without retrying
      let callsOn429 = 0
      const hit429 = await runTextFallback(
        { place_name: "Halifax", country: "Canada", question: "Weather?" },
        {
          mode: "ask",
          secretsPath,
          ledgerPath,
          now: "2026-10-05T12:02:00Z",
          fetchImpl: async () => {
            callsOn429++
            return { ok: false, status: 429, json: async () => ({}) }
          },
        }
      )
      assert.equal(callsOn429, 1, "must never retry-spam on HTTP 429")
      assert.equal(hit429.source, "cached_facts")
      assert.equal(readLedger(ledgerPath).rateLimited429, true)

      // Subsequent call in same month skips Gemini completely because 429 latched
      const after429 = await runTextFallback(
        { place_name: "Halifax", country: "Canada", question: "Weather?" },
        {
          mode: "ask",
          secretsPath,
          ledgerPath,
          now: "2026-10-05T12:03:00Z",
          fetchImpl: async () => {
            throw new Error("Gemini must stay skipped after 429 in same month")
          },
        }
      )
      assert.equal(after429.source, "cached_facts")

      // Corrupt secrets/ledger, Step 1/2/3 non-200 and throw branches
      const badJson = join(dir, "corrupt.json")
      writeFileSync(badJson, "{bad")
      assert.equal(readGeminiApiKey({}, badJson), "")
      assert.equal(readLedger(badJson), null)

      const step1NonOk = await runTextFallback(
        { place_name: "Halifax", country: "Canada", question: "Weather?" },
        {
          ollamaUrl: "http://127.0.0.1:11434",
          serverUrl: "http://127.0.0.1:18091",
          authToken: "tok",
          geminiApiKey: "k",
          ledgerPath: join(dir, "fresh-ledger.json"),
          now: "2026-11-01T00:00:00Z",
          fetchImpl: async (url) => {
            if (String(url).includes("11434")) return { ok: false, status: 503 }
            if (String(url).includes("18091")) return { ok: false, status: 500 }
            return { ok: true, status: 200, json: async () => ({ candidates: [] }) }
          },
        }
      )
      assert.equal(step1NonOk.source, "cached_facts")

      const geminiThrows = await runTextFallback(
        { place_name: "Halifax", country: "Canada", question: "Weather?" },
        {
          serverUrl: "http://127.0.0.1:8090",
          authToken: "tok",
          geminiApiKey: "k",
          ledgerPath: join(dir, "fresh2-ledger.json"),
          now: "2026-11-01T00:00:00Z",
          fetchImpl: async () => {
            throw new Error("network down")
          },
        }
      )
      assert.equal(geminiThrows.source, "cached_facts")

      const serverThrows = await runTextFallback(
        { date: "2026-09-28", place_name: "Halifax" },
        {
          mode: "journal",
          serverUrl: "http://127.0.0.1:18091",
          authToken: "tok",
          geminiApiKey: "k",
          ledgerPath: join(dir, "fresh3-ledger.json"),
          now: "2026-11-01T00:00:00Z",
          fetchImpl: async (url) => {
            if (String(url).includes("18091")) throw new Error("server down")
            return { ok: false, status: 500 }
          },
        }
      )
      assert.equal(serverThrows.source, "cached_facts")
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("rejects forbidden private media/medical inputs and supports CLI execution", async () => {
    await assert.rejects(
      () => runTextFallback({ question: "Hi", photos: ["raw.jpg"] }),
      /forbidden/i
    )

    const parsed = parseCliArgs([
      "--mode",
      "ask",
      "--place",
      "Halifax",
      "--country",
      "Canada",
      "--date",
      "2026-09-28",
      "--kind",
      "port",
      "--question",
      "What cash do we need?",
    ])
    assert.equal(parsed.mode, "ask")
    assert.equal(parsed.context.place_name, "Halifax")

    const missingSecrets = join(tmpdir(), "tp-missing-gemini-secrets.json")
    const lines = []
    const code = await runTextFallbackCli(
      ["--mode", "journal", "--place", "Halifax", "--country", "Canada", "--date", "2026-09-28"],
      { env: { TP_GEMINI_SECRETS_PATH: missingSecrets }, output: (s) => lines.push(s) }
    )
    assert.equal(code, 0)
    const payload = JSON.parse(lines.join(""))
    assert.equal(payload.source, "cached_facts")
    assert.match(payload.draft, /Halifax/)

    // Exercise default stdout output, default args, empty response fallbacks, and default ledger path
    const origWrite = process.stdout.write
    const prevSecretsEnv = process.env.TP_GEMINI_SECRETS_PATH
    process.stdout.write = () => true
    process.env.TP_GEMINI_SECRETS_PATH = missingSecrets
    try {
      assert.equal(await runTextFallbackCli(), 0)
    } finally {
      process.stdout.write = origWrite
      if (prevSecretsEnv === undefined) delete process.env.TP_GEMINI_SECRETS_PATH
      else process.env.TP_GEMINI_SECRETS_PATH = prevSecretsEnv
    }
    const emptyStep12 = await runTextFallback(
      { place_name: "Halifax", country: "Canada", question: "Hi" },
      {
        ollamaUrl: "http://127.0.0.1:11434",
        serverUrl: "http://127.0.0.1:18091",
        authToken: "tok",
        env: { TP_GEMINI_LEDGER_PATH: join(tmpdir(), "tp-default-env-ledger.json") },
        geminiApiKey: "k",
        fetchImpl: async (url) => {
          if (String(url).includes("11434")) return { ok: true, status: 200, json: async () => ({}) }
          if (String(url).includes("18091")) return { ok: true, status: 200, json: async () => ({}) }
          return {
            ok: true,
            status: 200,
            json: async () => ({
              candidates: [{ content: { parts: [{}] } }],
            }),
          }
        },
      }
    )
    assert.equal(emptyStep12.source, "cached_facts")
    const noUsageMeta = await runTextFallback(
      { place_name: "Halifax", country: "Canada", question: "Hi" },
      {
        geminiApiKey: "k",
        fetchImpl: async () => ({
          ok: true,
          status: 200,
          json: async () => ({
            candidates: [{ content: { parts: [{ text: "Default token fallback." }] } }],
          }),
        }),
      }
    )
    assert.equal(noUsageMeta.source, "gemini_subscription_quota")
  })
})
