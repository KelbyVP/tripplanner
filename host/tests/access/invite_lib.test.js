/**
 * Invite and register, pure half (TDD 6.4.14, D13, D25, gap C12).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const invite = require(join(root, "host/pb_hooks/routes/invite_lib.js"))
const words = require(join(root, "host/pb_hooks/invite_words.js"))

describe("the wordlist", () => {
  it("is long enough and holds no duplicate (expected)", () => {
    assert.equal(words.INVITE_WORDS.length, 128)
    assert.equal(new Set(words.INVITE_WORDS).size, 128)
  })

  it("holds only short lower-case words (boundary)", () => {
    const odd = words.INVITE_WORDS.filter(
      (w) => !/^[a-z]{3,6}$/.test(w)
    )
    assert.deepEqual(odd, [])
  })

  /** True when one substitution, insertion or deletion turns a into b. */
  function oneEditApart(a, b) {
    if (a.length === b.length) {
      let differ = 0
      for (let i = 0; i < a.length; i++) if (a[i] !== b[i]) differ++
      return differ === 1
    }
    if (Math.abs(a.length - b.length) !== 1) return false
    const short = a.length < b.length ? a : b
    const long = a.length < b.length ? b : a
    let i = 0
    let j = 0
    let skipped = 0
    while (i < short.length && j < long.length) {
      if (short[i] === long[j]) {
        i++
        j++
        continue
      }
      j++
      if (++skipped > 1) return false
    }
    return true
  }

  it("separates the detector's own cases (edge)", () => {
    assert.equal(oneEditApart("amber", "ember"), true)
    assert.equal(oneEditApart("pine", "spine"), true)
    assert.equal(oneEditApart("amber", "amber"), false)
    assert.equal(oneEditApart("amber", "umbra"), false)
    assert.equal(oneEditApart("acorn", "bacon"), false)
  })

  it("holds no two words one edit apart (expected)", () => {
    // The file's own claim: no two words differ in a way a person mishears
    // when a code is read aloud over a phone (D13). It was prose until this
    // test, and the first run of it found eleven pairs - amber/ember,
    // cable/fable/sable, candy/sandy, haven/raven, pine/vine, polar/solar
    // among them, which are exactly the confusions a phone reading produces.
    const list = words.INVITE_WORDS
    const pairs = []
    for (let i = 0; i < list.length; i++) {
      for (let j = i + 1; j < list.length; j++) {
        if (oneEditApart(list[i], list[j])) pairs.push(list[i] + "/" + list[j])
      }
    }
    assert.deepEqual(pairs, [])
  })
})

describe("mintCode", () => {
  it("draws four words joined by a hyphen (expected)", () => {
    let n = 0
    assert.equal(
      invite.mintCode(["a", "b", "c", "d", "e", "f", "g", "h",
        "i", "j", "k", "l", "m", "n", "o", "p"], () => n++),
      "a-b-c-d"
    )
    assert.equal(invite.CODE_WORDS, 4)
    assert.equal(invite.CODE_SEPARATOR, "-")
  })

  it("refuses a short list and a missing source (error)", () => {
    assert.throws(() => invite.mintCode(["a"], () => 0), /wordlist is too short/)
    assert.throws(() => invite.mintCode(null, () => 0), /wordlist is too short/)
    assert.throws(
      () => invite.mintCode(words.INVITE_WORDS, null),
      /no random-integer source/
    )
  })

  it("refuses an index outside the list (error)", () => {
    assert.throws(
      () => invite.mintCode(words.INVITE_WORDS, () => 999),
      /randomInt returned 999 outside the list/
    )
    assert.throws(
      () => invite.mintCode(words.INVITE_WORDS, () => -1),
      /outside the list/
    )
  })
})

describe("normalizeCode", () => {
  it("lower-cases, trims and hyphenates spaces (edge)", () => {
    assert.equal(invite.normalizeCode("  ACORN Amber BRICK cedar "), "acorn-amber-brick-cedar")
    assert.equal(invite.normalizeCode(null), "")
    assert.equal(invite.normalizeCode(undefined), "")
  })
})

describe("decideInvite", () => {
  it("accepts a request over scopes the caller owns (expected)", () => {
    assert.deepEqual(
      invite.decideInvite(
        { email: "a@b", home_scope: "s1", granted_scopes: ["s2"] },
        ["s1", "s2"]
      ),
      []
    )
  })

  it("demands an email that looks like one, and a home scope (error)", () => {
    const errors = invite.decideInvite({}, [])
    assert.deepEqual(errors, [
      "invite: email is required",
      "invite: home_scope is required",
    ])
    assert.deepEqual(invite.decideInvite({ email: "@b", home_scope: "s1" }, ["s1"]), [
      "invite: email is required",
    ])
  })

  it("names every scope the caller does not own (expected)", () => {
    assert.deepEqual(
      invite.decideInvite(
        { email: "a@b", home_scope: "s1", granted_scopes: ["s2", "s3", "s2"] },
        ["s1"]
      ),
      [
        "invite: the caller does not own scope s2",
        "invite: the caller does not own scope s3",
      ]
    )
  })

  it("refuses granted_scopes that is not a list (error)", () => {
    const errors = invite.decideInvite(
      { email: "a@b", home_scope: "s1", granted_scopes: "s2" },
      ["s1"]
    )
    assert.deepEqual(errors, ["invite: granted_scopes must be a list of scope ids"])
  })

  it("takes a junk body and a junk owned list (boundary)", () => {
    assert.equal(invite.decideInvite(null, null).length, 2)
    assert.equal(invite.decideInvite([], "nope").length, 2)
  })
})

describe("bindConflict", () => {
  it("refuses an existing account that is not the caller (error)", () => {
    assert.equal(
      invite.bindConflict("jill", "kelby"),
      "invite: that email already belongs to another user"
    )
  })

  it("allows the caller's own account and a brand-new email (expected)", () => {
    assert.equal(invite.bindConflict("kelby", "kelby"), "")
    assert.equal(invite.bindConflict("", "kelby"), "")
    assert.equal(invite.bindConflict(null, "kelby"), "")
  })
})

describe("decideRegister", () => {
  it("accepts an unredeemed code (expected)", () => {
    assert.deepEqual(
      invite.decideRegister({ code: "a-b-c-d", platform: "android" }, { redeemed: false }),
      []
    )
  })

  it("refuses a missing code, an unknown one and a spent one (error)", () => {
    assert.deepEqual(invite.decideRegister({}, null), ["register: code is required"])
    assert.deepEqual(invite.decideRegister({ code: "a-b-c-d" }, null), [
      "register: no invite carries that code",
    ])
    assert.deepEqual(invite.decideRegister({ code: "a-b-c-d" }, { redeemed: true }), [
      "register: that code has already been redeemed",
    ])
  })

  it("refuses a platform the devices column does not hold (error)", () => {
    assert.deepEqual(
      invite.decideRegister({ code: "a-b-c-d", platform: "ios" }, { redeemed: false }),
      ["register: platform 'ios' is not a devices platform"]
    )
  })

  it("reads nothing about scopes at all (expected)", () => {
    // Contract 7.5: a redeemed invite never changes scope membership, so the
    // decision must not so much as look at home_scope or granted_scopes.
    const source = invite.decideRegister.toString()
    assert.equal(source.includes("home_scope"), false)
    assert.equal(source.includes("granted_scopes"), false)
    assert.deepEqual(invite.decideRegister(null, { redeemed: false }), [
      "register: code is required",
    ])
  })
})

describe("deviceBodyFor", () => {
  it("takes the user and scope from the invite, never from the body (expected)", () => {
    const body = invite.deviceBodyFor(
      { label: "Jill phone", platform: "android", user: "attacker", scope: "elsewhere" },
      { user: "jill", home_scope: "scopeA" }
    )
    assert.equal(body.user, "jill")
    assert.equal(body.scope, "scopeA")
    assert.equal(body.created_by, "jill")
    assert.equal(body.label, "Jill phone")
  })

  it("defaults the platform and truncates a long label (edge)", () => {
    const body = invite.deviceBodyFor(
      { label: "x".repeat(200) },
      { user: "u", home_scope: "s" }
    )
    assert.equal(body.platform, "other")
    assert.equal(body.label.length, 120)
    assert.equal(invite.deviceBodyFor(null, { user: "u", home_scope: "s" }).label, "")
  })
})
