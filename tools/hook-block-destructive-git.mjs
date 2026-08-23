#!/usr/bin/env node
// PreToolUse guard: refuse git commands that discard uncommitted work.
//
// Why this exists: on 2026-08-22 something ran a restore/checkout over tracked paths in
// D:\projects\tripplanner and silently threw away hours of gate-green, uncommitted work -
// the engine wiring in catalog.js, after_write_lib.js and artwork.pb.js, plus the deletion
// of seven superseded hook twins. Untracked files survived; tracked edits did not. The gate
// then reported PASS at 1514 assertions instead of 1621, because the reverted tree was
// internally consistent with its own older tests. Nothing was committed, so nothing was
// recoverable.
//
// This repo routinely carries large amounts of uncommitted work by design (CLAUDE.md: commit
// only when Kelby asks). That makes a working-tree discard unrecoverable by default, so it
// gets a gate rather than a convention.
//
// Reads the PreToolUse payload on stdin, writes a permission decision on stdout.

import { readFileSync } from "node:fs";

// Each: [regex, what it would throw away]
const DESTRUCTIVE = [
  [/\bgit\s+(?:-\S+\s+)*restore\b(?![^|;&]*--staged\s*$)/, "git restore overwrites tracked files from the index or HEAD"],
  [/\bgit\s+(?:-\S+\s+)*checkout\s+(?:--\s|\.(?:\s|$)|-f\b|--force\b)/, "git checkout -- / . / --force discards tracked edits"],
  [/\bgit\s+(?:-\S+\s+)*clean\b[^|;&]*-[a-zA-Z]*[fdx]/, "git clean deletes untracked files - the only copy of new work"],
  [/\bgit\s+(?:-\S+\s+)*reset\s+[^|;&]*--hard/, "git reset --hard discards every uncommitted change"],
  [/\bgit\s+(?:-\S+\s+)*stash\b(?![^|;&]*\b(?:list|show)\b)/, "git stash removes changes from the working tree"],
  [/\bgit\s+(?:-\S+\s+)*worktree\s+remove\b[^|;&]*--force/, "git worktree remove --force discards a worktree's changes"],
];

// A commit message, a doc, or a printf can legitimately contain these words without invoking
// anything - this hook blocked its own commit that way. Only a real invocation counts, so drop
// heredoc bodies and keep only segments that begin a command.
// Wrappers this repo uses constantly - the real command lives inside their quoted argument,
// so a head-position check alone would let `powershell -Command "git ..."` straight through.
const WRAPPERS = [
  /^(?:powershell(?:\.exe)?|pwsh(?:\.exe)?)\b[\s\S]*?-Command\s+/i,
  /^(?:bash|sh|zsh)\s+-c\s+/,
  /^cmd(?:\.exe)?\s+\/c\s+/i,
  /^ssh\s+\S+\s+/,
  /^(?:sudo|env|nice|time|xargs)\s+/,
];

function unquote(s) {
  const t = s.trim();
  if (t.length > 1 && ((t[0] === '"' && t.at(-1) === '"') || (t[0] === "'" && t.at(-1) === "'"))) {
    return t.slice(1, -1);
  }
  return t;
}

function segmentsOf(s) {
  return s
    .split(/(?:^|[\n;]|&&|\|\||\||\(|\$\()/)
    .map((x) => x.trim())
    .filter(Boolean);
}

// A commit message, a doc, or an echo can legitimately contain these words without invoking
// anything - this hook blocked its own commit that way. Only a real invocation counts: drop
// heredoc bodies, unwrap shell wrappers, and keep only segments where git is the command.
function scrub(raw) {
  let s = raw;
  // strip heredoc bodies: <<'TAG' ... TAG / <<TAG ... TAG / <<-TAG ... TAG
  s = s.replace(/<<-?\s*(['"]?)([A-Za-z_][A-Za-z0-9_]*)\1[\s\S]*?^\s*\2\s*$/gm, " <<HEREDOC ");
  // an unterminated heredoc still hides its body
  s = s.replace(/<<-?\s*(['"]?)([A-Za-z_][A-Za-z0-9_]*)\1[\s\S]*$/, " <<HEREDOC ");

  const out = [];
  const queue = segmentsOf(s);
  let guard = 0;
  while (queue.length && guard++ < 200) {
    let seg = queue.shift();
    let unwrapped = false;
    for (const w of WRAPPERS) {
      if (w.test(seg)) {
        const inner = unquote(seg.replace(w, ""));
        if (inner && inner !== seg) {
          queue.push(...segmentsOf(inner));
          unwrapped = true;
        }
        break;
      }
    }
    if (unwrapped) continue;
    // git must be the command here, not a word inside someone's argument
    if (/^(?:\w+=\S+\s+)*git\s/.test(seg)) out.push(seg);
  }
  return out;
}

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
if (tool !== "Bash" && tool !== "PowerShell") allow();

const cmd = String(payload?.tool_input?.command ?? "");
if (!cmd.includes("git")) allow();

for (const segment of scrub(cmd)) {
  for (const [re, what] of DESTRUCTIVE) {
    if (!re.test(segment)) continue;
    deny(
      [
        "Refused: this discards uncommitted work.",
        "",
        `  ${what}`,
        "",
        "This repo carries large amounts of uncommitted work on purpose (CLAUDE.md: commit only",
        "when Kelby asks), so a working-tree discard here is unrecoverable - git has no copy and",
        "there is no checkpoint. On 2026-08-22 exactly this threw away the engine wiring and the",
        "seven hook-twin deletions, and the gate still reported PASS at 1514 assertions instead",
        "of 1621 because the reverted tree matched its own older tests.",
        "",
        "If you need to undo a specific edit, rewrite that file deliberately, or copy the tree",
        "aside first and say what you are discarding and why. Never sweep the working tree.",
      ].join("\n")
    );
  }
}

allow();

