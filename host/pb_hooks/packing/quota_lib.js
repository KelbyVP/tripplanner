/// <reference path="../../pb_data/types.d.ts" />
/**
 * Structured quota targets (TDD step 2b.7, gap C36).
 * No database, no network, no clock.
 *
 * `quota_targets.target` was a bare number, and a quota that can only be a
 * constant cannot say "one per formal night" or "two, plus one per three port
 * days" - which is what a packing quota is. Migration 019 replaces it with
 * `target_expr`, a small arithmetic expression over variables the packing
 * attribute pack declares. This library is the ONE author of what is a legal
 * expression and of what one evaluates to, so the AFTER_WRITE check and the
 * engine that will read these rows cannot disagree about either.
 *
 * The grammar is deliberately tiny - four operators, parentheses, numbers and
 * declared names - because it is curated data a person types, not a language.
 *
 * "Legal" is a statement about the row, not about one trip: `parse` refuses an
 * expression that cannot evaluate on ANY profile, which is why it constant-folds
 * divisors (D-18). A divisor that depends on a profile is legal and is judged at
 * evaluation, where the profile is known.
 *
 *
 *   expr   := term (('+' | '-') term)*
 *   term   := factor (('*' | '/') factor)*
 *   factor := NUMBER | NAME | '(' expr ')'
 */

var attributes = require("../packing_attributes_pack.js")

/** Longest legal expression. Mirrors the `target_expr` column width. */
var MAX_LENGTH = 200

/** The names an expression may use, from the pack. */
function variableIds() {
  var rows = attributes.quota_variables || []
  var out = []
  for (var i = 0; i < rows.length; i++) out.push(rows[i].id)
  return out
}

var NUMBER_RE = /^[0-9]+(\.[0-9]+)?$/
var NAME_RE = /^[a-z][a-z0-9_]*$/

function tokenize(text, errors) {
  var out = []
  var i = 0
  while (i < text.length) {
    var ch = text[i]
    if (ch === " " || ch === "\t") {
      i++
      continue
    }
    if ("+-*/()".indexOf(ch) >= 0) {
      out.push({ type: ch })
      i++
      continue
    }
    var run = ""
    while (i < text.length && /[A-Za-z0-9_.]/.test(text[i])) {
      run += text[i]
      i++
    }
    if (!run) {
      errors.push("unexpected character " + JSON.stringify(ch))
      return null
    }
    if (NUMBER_RE.test(run)) {
      out.push({ type: "number", value: Number(run) })
      continue
    }
    if (NAME_RE.test(run)) {
      if (variableIds().indexOf(run) < 0) {
        errors.push(
          "unknown quota variable " + JSON.stringify(run) +
          "; the packing attribute pack declares " + variableIds().join(", ")
        )
        return null
      }
      out.push({ type: "name", value: run })
      continue
    }
    errors.push("unreadable token " + JSON.stringify(run))
    return null
  }
  return out
}

function parseExpr(state) {
  var left = parseTerm(state)
  if (!left) return null
  while (state.at < state.tokens.length) {
    var type = state.tokens[state.at].type
    if (type !== "+" && type !== "-") break
    state.at++
    var right = parseTerm(state)
    if (!right) return null
    left = { op: type, left: left, right: right }
  }
  return left
}

function parseTerm(state) {
  var left = parseFactor(state)
  if (!left) return null
  while (state.at < state.tokens.length) {
    var type = state.tokens[state.at].type
    if (type !== "*" && type !== "/") break
    state.at++
    var right = parseFactor(state)
    if (!right) return null
    left = { op: type, left: left, right: right }
  }
  return left
}

function parseFactor(state) {
  if (state.at >= state.tokens.length) {
    state.errors.push("expression ends early")
    return null
  }
  var token = state.tokens[state.at]
  if (token.type === "number") {
    state.at++
    return { op: "const", value: token.value }
  }
  if (token.type === "name") {
    state.at++
    return { op: "var", value: token.value }
  }
  if (token.type === "(") {
    state.at++
    var inner = parseExpr(state)
    if (!inner) return null
    if (state.at >= state.tokens.length || state.tokens[state.at].type !== ")") {
      state.errors.push("unclosed (")
      return null
    }
    state.at++
    return inner
  }
  state.errors.push("unexpected " + token.type)
  return null
}

/**
 * Constant-fold a subtree to decide whether it names a variable, and what it
 * is worth when it does not.
 *
 * D-18: a divisor built only from numbers has the same value on every trip, so
 * a zero there is not an evaluation that failed on one profile - it is a row
 * that can never evaluate on any profile, and `parse` is the half that has to
 * refuse it. A divisor that names a variable is left alone: `x / formal_nights`
 * is legitimate curated data, and only the profile can say whether it divides
 * by zero, so that case still throws in `walk`.
 *
 * The zero divisor is reported bottom-up and the offending node reports itself
 * non-constant afterwards, so `3 / (1 / 0)` names the inner division once
 * rather than twice.
 *
 * @returns {{constant: boolean, value: number}}
 */
function foldConstant(node, errors) {
  if (node.op === "const") return { constant: true, value: node.value }
  if (node.op === "var") return { constant: false, value: 0 }
  var a = foldConstant(node.left, errors)
  var b = foldConstant(node.right, errors)
  if (node.op === "/" && b.constant && b.value === 0) {
    errors.push("quota target divides by a constant zero")
    return { constant: false, value: 0 }
  }
  if (!a.constant || !b.constant) return { constant: false, value: 0 }
  if (node.op === "+") return { constant: true, value: a.value + b.value }
  if (node.op === "-") return { constant: true, value: a.value - b.value }
  if (node.op === "*") return { constant: true, value: a.value * b.value }
  return { constant: true, value: a.value / b.value }
}

/**
 * @returns {{ok: boolean, ast: object|null, errors: string[]}}
 */
function parse(expression) {
  var errors = []
  var text = expression == null ? "" : String(expression).trim()
  if (!text) {
    errors.push("quota target expression is empty")
    return { ok: false, ast: null, errors: errors }
  }
  if (text.length > MAX_LENGTH) {
    errors.push("quota target expression is longer than " + MAX_LENGTH + " characters")
    return { ok: false, ast: null, errors: errors }
  }
  // No `!tokens.length` guard: `text` is non-empty after the trim above, and
  // tokenize either produces a token from it or returns null. A guard nothing
  // can reach reads as a case somebody handled (Brief 12 PR 8, C46 shape).
  var tokens = tokenize(text, errors)
  if (!tokens) return { ok: false, ast: null, errors: errors }
  var state = { tokens: tokens, at: 0, errors: errors }
  var ast = parseExpr(state)
  if (!ast) return { ok: false, ast: null, errors: errors }
  if (state.at !== tokens.length) {
    errors.push("trailing input after a complete expression")
    return { ok: false, ast: null, errors: errors }
  }
  var before = errors.length
  foldConstant(ast, errors)
  if (errors.length !== before) return { ok: false, ast: null, errors: errors }
  return { ok: true, ast: ast, errors: errors }
}

function walk(node, profile) {
  if (node.op === "const") return node.value
  if (node.op === "var") {
    // A trip still being planned has computed some variables and not others.
    // An absent one is none of that thing, which is 0 - not a throw.
    var raw = profile ? profile[node.value] : 0
    return typeof raw === "number" && isFinite(raw) ? raw : 0
  }
  var a = walk(node.left, profile)
  var b = walk(node.right, profile)
  if (node.op === "+") return a + b
  if (node.op === "-") return a - b
  if (node.op === "*") return a * b
  if (b === 0) {
    throw new Error("quota target would divide by zero")
  }
  return a / b
}

/**
 * The whole count this target asks for, given a trip profile.
 *
 * Rounded UP, because half a shirt is a shirt, and floored at 0, because a
 * negative quota is not a quota.
 */
function evaluate(expression, profile) {
  var parsed = parse(expression)
  if (!parsed.ok) {
    throw new Error("quota target is not a legal expression: " + parsed.errors.join("; "))
  }
  // No non-finite guard either. The grammar's only route to Infinity or NaN is
  // a division by zero: a constant one never gets past parse(), and a variable
  // one throws inside walk() before returning; a profile value that is not a
  // finite number is read as 0. So a guard here would be unreachable, and an
  // unreachable guard reads as a handled case.
  return Math.max(0, Math.ceil(walk(parsed.ast, profile)))
}

module.exports = {
  MAX_LENGTH: MAX_LENGTH,
  variableIds: variableIds,
  parse: parse,
  evaluate: evaluate,
}
