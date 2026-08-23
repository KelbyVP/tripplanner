#!/usr/bin/env node
// PreToolUse guard: an agent's model tier must be CHOSEN, never inherited by default.
//
// Why this exists: CLAUDE.md carries a model-tier table (Opus / Fable / Sonnet / Haiku),
// but on 2026-08-22 an orchestration run put ~100 agents on Opus by simply omitting the
// `model` option -- adversarial verifiers and gate-runners included. The rule was in prose
// and nothing enforced it. This hook makes the omission impossible to ship silently.
//
// It does NOT pick a tier. It only refuses the call that made no choice at all.
// Passing model: 'opus' explicitly is always fine -- that is a decision.
//
// Reads the PreToolUse payload on stdin, writes a permission decision on stdout.

import { readFileSync } from "node:fs";

const TIERS = [
  "  Opus   - coding, planning, review, design judgment, open-ended root-cause work",
  "  Fable  - novel derivation, adversarial review, subtle multi-system debugging,",
  "           long autonomous runs",
  "  Sonnet - prescriptive implementation: cause pinned, design dictated, stop",
  "           conditions explicit",
  "  Haiku  - mechanical sweeps, running a command and quoting its output",
];

function allow() {
  process.stdout.write("{}");
  process.exit(0);
}

function deny(reason) {
  process.stdout.write(
    JSON.stringify({
      hookSpecificOutput: {
        hookEventName: "PreToolUse",
        permissionDecision: "deny",
        permissionDecisionReason: reason,
      },
    })
  );
  process.exit(0);
}

// Walk forward from the '(' at openIdx and return the call's argument text,
// skipping over string and template literals so their parentheses do not count.
function balancedCall(src, openIdx) {
  let depth = 0;
  let quote = null;
  for (let i = openIdx; i < src.length; i++) {
    const c = src[i];
    if (quote) {
      if (c === "\\") { i++; continue; }
      if (c === quote) quote = null;
      continue;
    }
    if (c === '"' || c === "'" || c === "`") { quote = c; continue; }
    if (c === "(") depth++;
    else if (c === ")") {
      depth--;
      if (depth === 0) return src.slice(openIdx, i + 1);
    }
  }
  return src.slice(openIdx);
}

function findAgentCalls(src) {
  const calls = [];
  const re = /\bagent\s*\(/g;
  let m;
  while ((m = re.exec(src)) !== null) {
    const prev = src[m.index - 1];
    // skip identifiers that merely end in "agent" (subagent(, myAgent( ...)
    if (prev && /[A-Za-z0-9_$.]/.test(prev)) continue;
    const openIdx = src.indexOf("(", m.index);
    calls.push({ index: m.index, text: balancedCall(src, openIdx) });
  }
  return calls;
}

function hasModel(callText) {
  // strip nested agent(...) so an inner model: cannot satisfy the outer call
  let body = callText;
  const nested = findAgentCalls(body.slice(1));
  for (const n of nested) body = body.replace(n.text, "");
  return /\bmodel\s*:/.test(body);
}

function labelOf(callText) {
  const m = callText.match(/\blabel\s*:\s*[`'"]([^`'"]{0,60})/);
  if (m) return m[1];
  const p = callText.match(/[`'"]([^`'"\n]{0,50})/);
  return p ? p[1].trim().slice(0, 50) + "..." : "(unlabelled)";
}

let raw = "";
try {
  raw = readFileSync(0, "utf8");
} catch {
  allow();
}

let payload;
try {
  payload = JSON.parse(raw);
} catch {
  allow(); // never block on a payload we cannot read
}

const tool = payload?.tool_name;
const input = payload?.tool_input ?? {};

if (tool === "Agent") {
  // a fork inherits the parent model by design; `model` is ignored there
  if (input.subagent_type === "fork") allow();
  if (typeof input.model === "string" && input.model.trim()) allow();
  deny(
    [
      "Model tier not chosen for this Agent call.",
      "",
      'Pass `model` explicitly. CLAUDE.md "Model tiers for agents":',
      ...TIERS,
      "",
      "Omitting it inherits the session model (Opus) by accident rather than by",
      "decision -- the exact failure this guard exists to prevent. If Opus IS right",
      'for this task, say so: model: "opus".',
    ].join("\n")
  );
}

if (tool === "Workflow") {
  let src = typeof input.script === "string" ? input.script : "";
  if (!src && typeof input.scriptPath === "string") {
    try { src = readFileSync(input.scriptPath, "utf8"); } catch { allow(); }
  }
  if (!src) allow();

  const calls = findAgentCalls(src);
  if (calls.length === 0) allow();

  const bare = calls.filter((c) => !hasModel(c.text));
  if (bare.length === 0) allow();

  const shown = bare.slice(0, 12).map((c) => "  - " + labelOf(c.text));
  const more = bare.length > shown.length ? `  ... and ${bare.length - shown.length} more` : null;

  deny(
    [
      `Model tier not chosen for ${bare.length} of ${calls.length} agent() call(s) in this workflow:`,
      ...shown,
      ...(more ? [more] : []),
      "",
      'Give every agent() an explicit `model`. CLAUDE.md "Model tiers for agents":',
      ...TIERS,
      "",
      "Omitting it inherits the session model (Opus) for every agent -- verifiers and",
      "gate-runners included. Tier each call to its actual work. Choosing opus is fine;",
      "not choosing is not.",
    ].join("\n")
  );
}

allow();
