# PR 05 draft fix r1 — `03-pr-05.md` (wave: shared Google consent library)

- Fixed: `docs/reviews/wave-google-consent/03-pr-05.md` — rewritten in place
  against the PR 05 draft review `04-pr-05.md` (2 major, 7 nit, ended
  MAJOR_ISSUES), amending the two majors only, exactly as that review states
  them.
- Also read: `01-spec.md` (718 lines, ends `SPEC_DONE` — the PR 05 entry
  679–699 with the call-out requirement 696–699, the TripPlanner section
  422–447, the vendor-row rules 475–487, the test pins 526–573, the done-when
  578–598) and `04-pr-05.md` (2 major, 7 nit) to verify each fix against the
  spec and the findings as received; the cited product lines re-opened at
  their lines (`host/DriveOAuth.cpp` 141–145; the landed library's
  `googleconsent/include/kvp/googleconsent/consent.h` 171, 248–250 in the
  kvp-shared checkout).
- Date: 2026-10-04
- `03-pr-05.md` is the only file changed: no product source, test file,
  spec, or review file in any checkout is touched. The draft keeps its shape
  (Title / Checkout / File touch list / Per-file plan / Test changes /
  Done-when / Review carry-over, closing paragraph), is now 630 lines
  (was 592), and still ends `DRAFT_DONE`. No nit's text is resolved; the
  seven nits' dispositions stand for the implement stage as scoped.

## Majors as received

- **major-1** (`04-pr-05.md`): the draft's `expires_in` delta story misstates
  today's behavior and omits the field's real delta. On this project's Qt
  6.11.1 `QJsonValue(3600.5).toInt()` returns 0 — Qt returns the default
  unless the double is exactly integral; it never truncates — so today's
  `!expires.isDouble() || expires.toInt() <= 0` (cpp 141–145) already
  refuses a fractional `expires_in` with `bad_expires_in`, and
  `parseRefusesAFractionalExpiresIn` ("today's toInt() truncation dies
  here") would pass on today's code — illustrative, contradicting the
  draft's own "each decisive rather than illustrative" standard. The field's
  genuine delta is unlisted: a positive `expires_in` beyond `int`'s range
  but within `long long` (2^31 verified empirically in the review) is
  refused today (`toInt()` → 0) and accepted after the reroute (the library
  takes any positive `long long`, consent.h 248–250), then narrowed to `int`
  by the wrapper as the mapping note already discloses. **Ride-or-fix: fix
  in this draft's text** — rewrite the `bad_expires_in` row and delta item
  (c), re-label the fractional fixture, give the real delta a genuinely
  decisive owning fixture, and carry the corrected delta list into the
  done-when's call-out list.
- **major-2** (`04-pr-05.md`): "`+` → space is **no delta**: `QUrl::
  FullyDecoded` and the library's pin (consent.h 171) agree" is false and
  cites the line that pins the opposite. Empirically on Qt 6.11.1
  `QUrlQuery` returns `a+b` literal for `code=a+b` in both `FullyDecoded`
  and default modes, while the library's `parse_redirect` returns ok=1 with
  code `a b` (consent.h 171 "'+' -> space"; PR 02 shipped the rule's owning
  fixture). A `+`-bearing code is accepted today with the literal `+` and
  exchangeable; after the reroute it parses to a space and the exchange
  fails — a reachable, meaning-changing input-class delta presented as
  not-a-delta, with no owning fixture. **Ride-or-fix: fix in this draft's
  text** — delete the false claim, move `+` → space into the Behavior delta
  list with its route spelled out, and give it an owning fixture (a fixture
  is the default; the input class is not judged unreachable).

## major-1 — the `expires_in` delta story — TAKEN

Five edits, all inside the four sites the finding names plus the
consequential slot count:

1. **Token-half mapping table, `bad_expires_in` row (now draft line 380).**
   Old: "unchanged for absent/zero/negative (all refused today, cpp
   141–145); **the delta: a fractional float now refuses** where today's
   `QJsonValue::toInt()` truncated 3600.5 to 3600 — the library's
   no-coercion rule (consent.h 248–251, fixtures 560–563)". New: the row
   states fractional floats are refused **today** (quoting cpp 141–145's
   `!expires.isDouble() || expires.toInt() <= 0`; `QJsonValue(3600.5)
   .toInt()` returns the 0 default on Qt 6.11.1 — Qt never truncates) and
   refused identically after the reroute (no-coercion, consent.h 248–250,
   fixtures 560–563), and names the field's real delta: a positive
   `expires_in` beyond `int`'s range but within `long long` (2^31, verified
   empirically in the review) is **refused today** (`toInt()` → 0, the
   `<= 0` check fires) and **accepted after the reroute** (any positive
   `long long`, consent.h 248–250), then narrowed to `int` by the wrapper
   as the mapping note (item 5) already discloses. The positivity cite is
   248–250 per the review's own span.
2. **Behavior delta (c) (now draft lines 404–413).** Old: "**(c)** a
   fractional `expires_in` now refuses `bad_expires_in` where
   `QJsonValue::toInt()` silently truncated;". New: (c) states the real
   delta — a positive `expires_in` beyond `int`'s range but within
   `long long` is **accepted after the reroute** where today's code refuses
   it (`toInt()` returns the 0 default for the out-of-range double; Qt
   never truncates), the library taking any positive `long long` (consent.h
   248–250) before the wrapper's already-disclosed narrowing to `int` — and
   states fractional `expires_in` is refused by today's code on the same
   `<= 0` check and refused identically after the reroute: unchanged, not a
   delta.
3. **Test plan, `parseRefusesAFractionalExpiresIn` (now draft lines
   503–510).** Old: "`expires_in: 3600.5` → refused (`bad_expires_in`):
   today's `toInt()` truncation dies here." New: the fixture is
   **re-labeled illustrative, not decisive** — it passes on today's code,
   since `QJsonValue(3600.5).toInt()` returns the 0 default — and is kept
   as the integration-side pin of the library's no-coercion rule riding
   through the wrapper. The additive-list header (now draft lines 470–471)
   now reads "each decisive rather than illustrative — with one relabeled
   illustrative, disclosed in place below", so the list no longer
   contradicts itself.
4. **Test plan, new `parseAcceptsAnOverIntPositiveExpiresIn` (now draft
   lines 511–518).** The field's real delta gets its genuinely decisive
   owning fixture: `expires_in: 2147483648` (2^31) → **accepted** after the
   reroute (any positive `long long`, consent.h 248–250), asserted as ok
   with an empty refusal, the narrowed `int` value staying
   unpinned-and-disclosed per the mapping note (item 5) — it **fails on
   today's code**, which refuses the same input (`toInt()` → 0, cpp
   141–145; 2^31 verified empirically in the review).
5. **Done-when, call-out list (now draft lines 569–574).** The corrected
   delta list is carried: the call-out now names "the `bad_json`/
   over-`int`-positive-`expires_in`/field-order items the delta list names"
   where it previously named "fractional-`expires_in`". Consequential
   count edit: the ctest done-when bullet (now draft line 566) says "the
   eight new slots" where it said "the six" — the two majors add one owning
   fixture each (`redirectParseDecodesPlusToSpace`,
   `parseAcceptsAnOverIntPositiveExpiresIn`).

## major-2 — "`+` → space is no delta" — TAKEN

Three edits:

1. **Redirect-half mapping bullet (now draft lines 358–366).** The false
   sentence "`+` → space is **no delta**: `QUrl::FullyDecoded` and the
   library's pin (consent.h 171) agree" is deleted. The bullet now ends:
   "`+` → space **is a delta** — the redirect half's one success-path value
   change, carried in Behavior delta (f) below with its route and owning
   fixture." The bullet's order-delta substance (bad_query before
   state comparison) is untouched.
2. **Behavior delta list, new item (f) (now draft lines 416–422).** The
   delta moves into the list with its route spelled out: a raw `+` in a
   redirect code — the library decodes `+` to space (consent.h 171) where
   Qt's `QUrlQuery` decode keeps the literal `+` (`FullyDecoded` and
   default mode alike, verified empirically on Qt 6.11.1): the value
   changes and the parse still succeeds, so a `+`-bearing code is accepted
   today with the literal `+` and exchangeable, and after the reroute it
   parses to a space and the exchange fails. (The old (e) clause is
   re-terminated with a semicolon; its text is otherwise unchanged.)
3. **Test plan, new owning fixture `redirectParseDecodesPlusToSpace` (now
   draft lines 493–499).** `code=a+b&state=<matching>` → ok=true with the
   decoded code `a b` (consent.h 171: `'+' -> space`) — the assertion fails
   on today's code, whose `QUrlQuery` decode returns the literal `a+b` in
   both modes (verified empirically in the review). A fixture is the
   default and none of the draft's other corners supports judging the
   input class unreachable: the review found it reachable and meaning-
   changing, and the fixture owns exactly that.

## Nits left untouched per scope

Per the fix's scope, no nit is resolved and no nit's text is altered; the
seven ride-or-fix dispositions in `04-pr-05.md` stand for the implement
stage (nit-1 rides there; nits 2–7 are that stage's to apply to the draft
text). Verified byte-identical after the fix:

- **nit-1** (two doc-comment word edits beyond the touch list) — ride to
  the implement stage: the touch-list rows (draft 86) and the disclosed
  two-word comment edits stand as written.
- **nit-2** (the one-by-one re-check skips tst 628–669) — fix in this
  draft's text at the implement stage: the ranges "(551–626, 671–690)"
  (draft 462–463) are unchanged.
- **nit-3** (delta item (b)'s scope clause) — fix in this draft's text at
  the implement stage: (b) still reads "accepted or carried them" (draft
  402–404); only (c) was rewritten beside it.
- **nit-4** ("singleTask" vs the manifest's `singleTop`) — fix in this
  draft's text at the implement stage: "singleTask" stands at draft 107,
  563, and 628.
- **nit-5** (the absence-is-absence claim cites a library guarantee the
  header does not pin) — fix in this draft's text at the implement stage:
  draft 457–458 and 338 are unchanged.
- **nit-6** (the delta list presents the token-body change as order-only) —
  fix in this draft's text at the implement stage: (e) still names only the
  field order (draft 415–416) and per-file item 4 is unchanged; (f) was
  appended after (e), not into it.
- **nit-7** (positivity cite 249–250 vs 248–250; the csprng chain's steps)
  — fix in this draft's text at the implement stage: draft 338 and the
  kit-CMake chain cite are unchanged. The new major-1 text cites 248–250
  where it states the positivity rule fresh, matching the review's own
  span, without touching nit-7's sites.

## Nothing else moved

- Title, header block, Checkout, File touch list, must-not-touch list, the
  vendored-row and kit-CMake plan sections, and reroute items 1–4: unchanged.
- Reroute item 5 (the mapping note the majors reference): unchanged — the
  narrowing disclosure it already carries is what the corrected row and
  delta (c) point to.
- The `bad_query`/`value_too_long`/`bad_json`/`bad_token_type` rows of both
  mapping tables, delta items (a), (b), (d), (e), the "Not a delta" clause,
  and the "Nothing new can hang" tail: unchanged.
- The existing-slot re-check paragraph, the other additive fixtures, the
  byte-order assertion bullet, and the "deliberately does not do" paragraph:
  unchanged.
- Review carry-over and the closing paragraph: unchanged, word for word.
- The draft ends `DRAFT_DONE`; this report is the only new file.

FIX_DONE
