# PR 05 draft re-review r2 — TripPlanner: vendor the library and reroute DriveOAuth

- Reviewed: the amended PR 05 draft `03-pr-05.md` (630 lines, ends
  `DRAFT_DONE`) — the fix-r1 rewrite in place per the majors only — against
  the same basis the r1 review used: `01-spec.md`'s PR 05 entry (679–699, the
  call-out requirement 696–699) and the TripPlanner section it cites (422–447
  — the reroute mapping 424–443, the untouched plumbing 445–447), the
  vendor-row rules (475–487), the installed-redirect test pin (526–530), the
  redirect-order fixtures (531–546), the token-half golden and parse pins
  (550–573), the done-when (578–598), the Risks drift note (617–619), and the
  PR-stack dependency (621–625) — `01-spec.md` read in the kvp-shared
  checkout's `docs/reviews/wave-google-consent/`.
- Also read: the fix report `04-pr-05-fix-r1.md` (ends `FIX_DONE`) and the r1
  review `04-pr-05.md` (MAJOR_ISSUES, 2 major, 7 nit) — the findings re-opened
  at their citations; `02-spec-review-r3.md` (NO_MAJOR_ISSUES, 0 major,
  5 nit); the cleared drafts' shape — `03-pr-01.md`, `03-pr-02.md`,
  `03-pr-03.md` (kvp-shared) and Diet's `03-pr-04.md` (Title / Checkout / File
  touch list / Per-file plan / Test changes / Done-when / Review carry-over,
  closing paragraph, `DRAFT_DONE`); Diet's `05-pr-04.md` (ends
  `IMPLEMENT_DONE`) and `06-pr-04-review.md` (NO_MAJOR_ISSUES, 0 major,
  3 nit); `05-pr-03.md`, `06-pr-03-review.md`, `06-pr-01/02-review.md`
  (their endings re-opened); and the checkout artifacts: TripPlanner's
  `host/tools/lib/vendor-sync.mjs`, `host/tools/sync-vendored.mjs`,
  `kit/CMakeLists.txt`, the top-level `CMakeLists.txt`, `host/CMakeLists.txt`,
  `host/tests/CMakeLists.txt`, `host/DriveOAuth.{h,cpp}`,
  `host/DriveUploadTransport.{h,cpp}`, `host/DriveConsentSignIn.cpp`,
  `host/DriveHttp.cpp`, `app/android/AndroidManifest.xml`,
  `app/android/build.gradle`, `host/tests/tst_drive_transport.cpp`,
  `tools/verify.ps1`, `tools/verify-ui.ps1`, `.github/workflows/ci.yml`, and
  the landed library's `googleconsent/include/kvp/googleconsent/consent.h`,
  `googleconsent/CMakeLists.txt`, and `googleconsent/src/` in the kvp-shared
  checkout.
- Mode: adversarial re-review of the amended draft (r2). Fix r1's scope was
  the two majors only, by design; the seven r1 nits were deliberately left
  unresolved and their dispositions stand for the implement stage. This
  review does not treat the majors-only scope itself as a finding.
- Date: 2026-10-04
- Tally: **0 major, 8 nit**
- This review edited no file in any checkout except writing this report.

## Verified from the checkout, not the report's word

- **Every amended site opened at its line, and the majors re-proven
  empirically by this review's own harnesses** (the project's Qt 6.11.1 at
  `~/Qt/6.11.1/gcc_arm64`; the library's five `.c` files compiled C11 straight
  from the kvp-shared tree — nothing inherited from the r1 report's word):
  1. `QJsonValue(3600.5).toInt()` → **0**; `QJsonValue(3600.0).toInt()` →
     3600; a parsed `{"expires_in":2147483648}` is a double with
     `toInt()` → **0** (`toDouble()` = 2^31); the grid 2147483647 → itself,
     2147483647.5 → 0, 3600.9 → 0 pins the true rule: the value only when the
     double is exactly integral **and within int's range**, the default
     otherwise. Today's cpp 141–145 (`!expires.isDouble() ||
     expires.toInt() <= 0`, verified at the lines) therefore already refuses
     both the fractional and the over-`int`-positive input — and the library,
     same inputs, refuses 3600.5 with `bad_expires_in` and **accepts** 2^31
     (`ok=1, expires_in=2147483648`, any positive `long long`, consent.h
     248–250 as cited).
  2. Through today's own construction `QUrlQuery{QUrl(url)}` on the
     registered redirect: `code=a+b` → **`a+b`** in default and
     `FullyDecoded` modes alike; `%ZZ` returns literal; `4%2F…` decodes to
     `4/…`. The library's `parse_redirect` on the same input returns
     `ok=1` with code **`a b`** — consent.h 171's `'+' -> space` pin is live,
     and the two disagree exactly as the amended delta (f) states.
  3. Today's body bytes replicated (`QUrlQuery::query(FullyEncoded)` in the
     cpp 84–89 / 97–100 order): grant_type, client_id, redirect_uri, code,
     code_verifier with raw `:` and `/`; refresh grant_type, client_id,
     refresh_token with raw `//`. The library, same inputs: the pinned orders
     grant_type, code, code_verifier, client_id, redirect_uri and
     grant_type, refresh_token, client_id with `%3A`/`%2F` encoding and **no
     `client_secret=`** in either body (consent.h 210–213, 218–221,
     203–206) — confirming both nit-6's premise and the `NULL`-omits rule.
  4. `build_installed_redirect_uri(kRegisteredClientId, …)` is
     **byte-identical** to `kRegisteredRedirect` (tst 37–38) and
     `pkce_challenge` answers the RFC 7636 vector exactly — the equality
     pin's substance re-proven.
- **The test file's map verifies**: 26 declared slots at 119–144 (counted);
  every range the re-check names opened — client-id 147–166, consent-URL
  168–196/198–218/226–236/238–257/259–269, RFC vector 220–224, mint
  contract 271–285, redirect 287–341 (the `4/…` decode at 300,
  `access_denied` verbatim at 315, the mismatch's empty code at 327–329,
  `no_code` at 332–341), bodies 343–365 and 390–407 per-field via
  `QUrlQuery`, token-parse 367–388 / 409–434 (absence assertion at
  423–424) / 436–465 / 467–483, scope-policy triple 485–549, end-to-end
  551–626 and 671–690 riding the untouched `DriveConsentSignIn` and
  `DriveHttp`'s inline access-token read (DriveHttp.cpp 66–73) — with
  `secondDeliveryIsIgnoredWhileExchanging` at tst 628–669 between them
  (nit-2's gap, still open by design).
- **The amended draft is self-consistent with the fix**: no remnant of the
  false "`+` → space is no delta" claim survives anywhere (swept); the
  additive-list header (470–471) discloses the one relabeled illustrative;
  the done-when's ctest bullet says "the eight new slots" (566) and the
  additive list does hold eight new slots plus the grown byte-order
  assertions; the draft ends `DRAFT_DONE` at 630 lines as the fix report
  states.

## major-1 — the `expires_in` delta story — RESOLVED, verified at all five sites

1. **Token-half mapping row (`bad_expires_in`, draft 380)**: now states the
   true behavior — fractional refused **today** (quoting cpp 141–145 and the
   0-default semantics) and refused identically after the reroute (the
   library's no-coercion rule, consent.h 248–250; spec fixtures 560–563
   verified at the lines) — and names the field's real delta: a positive
   `expires_in` beyond `int`'s range but within `long long` (2^31) is refused
   today (`toInt()` → 0, so `<= 0` fires) and accepted after the reroute,
   then narrowed to `int` by the wrapper per the mapping note (item 5)'s
   already-standing disclosure (draft 335–338, unchanged as the fix report
   says). Every claim in the row reproduces in harness 1.
2. **Behavior delta (c) (draft 404–413)**: the phantom fractional delta is
   gone; (c) states the real delta with its route — accepted after where
   refused today — and closes with "fractional `expires_in` is refused by
   today's code on the same `<= 0` check and refused identically after the
   reroute — unchanged, not a delta". Correct on both corners (harness 1).
3. **`parseRefusesAFractionalExpiresIn` (draft 503–510)**: re-labeled
   **illustrative, not decisive**, with the honest reason (it passes on
   today's code), kept as the integration-side pin of the no-coercion rule;
   the additive-list header (470–471) no longer contradicts the list.
4. **`parseAcceptsAnOverIntPositiveExpiresIn` (draft 511–518)**: the real
   delta's genuinely decisive owning fixture — `expires_in: 2147483648`
   asserted accepted after the reroute, fails on today's code (`toInt()` →
   0), the narrowed value staying unpinned-and-disclosed per item 5. Decisive
   on both sides per harness 1.
5. **Done-when call-out (draft 569–574)**: carries the corrected list — the
   `+` → space decode and "the `bad_json`/over-`int`-positive-
   `expires_in`/field-order items the delta list names" — with fractional
   `expires_in` no longer named as a delta; the consequential count edit
   ("the eight new slots", 566) verifies by count.

**Resolved.** The delta story now states today's behavior truly, lists the
field's real delta with its route and owning fixture, and the call-out
inherits the corrected list — exactly what the r1 ride-or-fix demanded.

## major-2 — "`+` → space is no delta" — RESOLVED, verified in all three edits

1. **Redirect-half mapping bullet (draft 358–366)**: the false sentence is
   gone (swept the whole draft); the bullet now ends "`+` → space **is a
   delta** — the redirect half's one success-path value change, carried in
   Behavior delta (f) below with its route and owning fixture", and the
   bullet's decode-first order substance is intact (consent.h 169–180; spec
   537–540 re-opened).
2. **Behavior delta (f) (draft 416–422)**: the delta sits in the list with
   its route spelled out exactly as the finding prescribed — the value
   changes and the parse still succeeds, so a `+`-bearing code is accepted
   today with the literal `+` and exchangeable, and after the reroute it
   parses to a space and the exchange fails. Both halves reproduce in
   harness 2 (Qt keeps `+` literal in both modes; the library returns
   `a b` per consent.h 171).
3. **Owning fixture `redirectParseDecodesPlusToSpace` (draft 493–499)**:
   `code=a+b&state=<matching>` → ok=true with decoded code `a b` — the
   assertion fails on today's code (harness 2), so it is decisive; a fixture
   was the default and no unreachability disclosure was needed, matching the
   finding's ride-or-fix.

**Resolved.** The input class is now presented as the delta it is, with its
route and its owning fixture.

## The r1 adversarial basis, re-run over the amended draft

- **Touch list vs spec 682–689**: the five named surfaces all match — the
  one `googleconsent` row, the generated `kit/vendor/googleconsent/**`
  minted by the named command against a clean PR 03-merge-revision worktree
  with banners intact (the no-git-metadata disclosure pinned to the wave's
  records: `05-pr-03.md` ends `IMPLEMENT_DONE` and `06-pr-03-review.md` ends
  NO_MAJOR_ISSUES over this tree — both endings re-opened — with Oct 2–3
  library mtimes confirmed by this review's own `ls`, and Diet's independent
  verification at `06-pr-04-review.md` 72–74), the kit CMake compiling the
  five vendored C files, `host/DriveOAuth.{h,cpp}` rerouted per the mapping,
  and the tests with the installed-redirect equality first. The one excess —
  the two doc-comment word edits (vendor-sync.mjs 46; sync-vendored.mjs 2,
  both verified at the lines) — remains disclosed in the touch-list table:
  **nit-1, ride, unchanged** (spec 682–689 never names `sync-vendored.mjs`).
- **Must-not-touch vs spec 690–695**: verified item by item against the
  files — `DriveUploadTransport`'s consent flow and persistence beyond the
  two mapping-named mint bodies (428–429; the helpers verified at cpp 39–47
  and 51–54, `consentUrl` 92–123 with the 110/117 calls, pending keys
  34–35/100–101, keep-own 190–194), `DriveHttp` compiling unchanged (its
  three wrapper calls at 63/191/200 verified, inline read 66–73),
  byte-identical `driveUploadBody`/`driveUploadBoundary` (cpp 104–129,
  23–26), zero-edit `DriveConsentSignIn` (147, 161, the `!decision.ok`
  branch 162–167), the manifest and its VIEW intent-filter scheme (47, 52)
  and the registered client id (27–28), and none of the other three
  checkouts (kvp-shared consumed via the sync tool only). Still labeled
  "singleTask" at draft 107/563/628 against the manifest's
  `launchMode="singleTop"` (AndroidManifest.xml 39): **nit-4, present by
  design**.
- **The six-call mapping's pinned elements**: free-function shape kept
  (424; every declaration in `DriveOAuth.h` verified), the two mints
  (428–429), `driveRedirectUri` → `build_installed_redirect_uri` with the
  disclosed keep-the-function reading, `driveParseRedirect` with the
  state-first order and verbatim refusal strings (consent.h 167–194), the
  two builders with `client_secret = NULL` omitting the field entirely
  (consent.h 203–206 — confirmed live, harness 3), the scope policy reading
  `kvp_gconsent_token::scope` and staying in TripPlanner (435–437), and the
  new/delta refusals landing on the existing parse-failure routes with both
  structs unchanged — no new refusal name, no new error kind (442–443;
  consumers branch on `ok` alone at DriveUploadTransport.cpp 180 and
  DriveConsentSignIn.cpp 162). The token-half table's other rows re-opened:
  `bad_json`'s route disclosure, `bad_token_type`'s behavior-preserving
  call (cpp 146–150 verified — TripPlanner has always refused absent and
  non-Bearer), `value_too_long`'s name-change disclosure for over-long
  scopes (consent.h 74–77, 182–185, 254–255).
- **The disclosed readings, re-judged**: (1) keeping the `driveRedirectUri`
  free function against spec 530's "deleted (PR 05)" — still honestly
  disclosed with both governing sentences and the named alternative; the
  equality pin's substance is real (harness 3); the three callers remain
  exactly `DriveUploadTransport.cpp` 110/150 and `DriveConsentSignIn.cpp`
  147. Holds. (2) The unpinned-and-disclosed negative corners — ERR_NULL
  unreachable claims hold (`toUtf8().constData()` of an empty QString is a
  valid `""` pointer; the JSON pointer is never NULL), ERR_SMALL cannot
  arise at the pinned buffer sizes (the library's own golden body is 301
  bytes against `KVP_GCONSENT_FORM_MAX` 2048 — harness 3), the ERR_ENTROPY
  → empty-QString disposition keeps its must-not-touch rationale. Hold,
  except the token-side success-path corner, which is still nit-5. (3) The
  field-order change disclosure — present with owning prefix fixtures; the
  value-encoding part is still unlisted (**nit-6, present by design**;
  harness 3 re-confirms `%3A`/`%2F` beside the order). (4) The decode-first
  order delta — still disclosed with its owning fixture per consent.h
  169–180 and spec 537–540; the `%ZZ`-literal premise re-proven (harness 2).
- **The carry-over record**: re-opened at the Diet files. `06-pr-04-review.md`
  ends NO_MAJOR_ISSUES, tally 0 major / 3 nit; the three nits are prose
  precision items in Diet's `05-pr-04.md` at exactly the draft's cited lines
  (290-vs-291 at 169–171; the `HitLoopbackEchoState` `state`-site mislabel at
  207–209; `refreshFailsWhenExpiresInMissing` counted among fixtures
  decisive without `token_type` at 233–238), each dispositioned
  "Ride-or-fix: ride" in that review, none requiring code or test change
  anywhere — the draft records exactly this and assigns nothing to PR 05,
  and this review does not re-open them. Diet's `enable_language(C)`
  necessity (`06-pr-04-review.md` 187–198) has no TripPlanner counterpart
  (top-level `LANGUAGES C CXX` at 2, verified). The PR 03 review's two nits
  and their "nothing for PR 04–06" dispositions verify as quoted (Diet's
  `03-pr-04.md` 344–354), and `02-spec-review-r3.md`'s N1–N5 dispositions
  match the draft's record with the same two load-bearing facts (the closed
  vocabulary at consent.h 78–81; the pinned decision orders at 167–194 and
  244–268). `06-pr-01/02-review.md` endings re-opened: both NO_MAJOR_ISSUES.
- **Citation sweep**: every product-file line the amended draft cites was
  opened at its line this round — the vendor-sync table and rules (58–92,
  54–57, 129–142, 218–247, 253–290), sync-vendored (2, 44–61),
  kit/CMakeLists (15–22, 23–66, 68–71), top-level (2, 44–63 with the
  48–54 early return), host (22–24, 27–43), tests registration (60–61),
  `DriveOAuth.{h,cpp}` at every cited span (including the field orders
  84–89/97–100 and the token-type check 146–150), the manifest (39, 47,
  52), build.gradle 94, the gates (`verify.ps1` 159, `ci.yml` 27/31,
  `verify-ui.ps1` 1468–1471's exclusion), consent.h at every cited span
  (including 171, 203–206, 210–221, 235–242, 248–251, 257–265) and
  googleconsent/CMakeLists.txt (8–18, 20–23, 26–30, 35–37, 39–40; no
  `find_package(Qt6)` anywhere, per 1–5 and 32–34). All verify.

## The seven r1 nits — all still present, deliberately unresolved; severity re-confirmed

Each re-opened at its site in the amended draft; each is supported at nit
severity by this review's own verification, and per the majors-only fix
scope **nit-1 rides to the implement stage and nits 2–7 are that stage's to
apply to the draft text**:

- **nit-1** — the two doc-comment word edits (draft 86; vendor-sync.mjs 46,
  sync-vendored.mjs 2) exceed the entry's touch list. Ride (implement stage
  discloses the one-file comment extension in the PR description or drops
  the edit).
- **nit-2** — the one-by-one re-check's ranges "(551–626, 671–690)" (draft
  462–463) still skip `secondDeliveryIsIgnoredWhileExchanging` (tst 628–669;
  slot map verified). The slot's premise holds (duplicate-delivery guard in
  the untouched `DriveConsentSignIn`, clean query). Fix in the draft's text
  at the implement stage.
- **nit-3** — delta (b) still says scopes were "accepted or carried" where
  today's policy refused any non-drive.file-form scope `bad_scope` (cpp
  151–162; draft 402–404). The token-half table two paragraphs up correctly
  discloses the name change. Fix in the draft's text at the implement stage.
- **nit-4** — "singleTask" (draft 107, 563, 628) vs the manifest's
  `launchMode="singleTop"` (39). Fix in the draft's text at the implement
  stage; the spec's own 447/692 slip is upstream's.
- **nit-5** — draft 338 ("`has_refresh` is not read") and 457–458 ("the
  library reports `has_refresh = 0` and an empty `refresh_token`") still
  attribute a success-path guarantee the header does not pin: consent.h pins
  empty payload fields **on refusals** (260–263) and reports refresh
  presence as a fact (233–234, 264–265), leaving the success-path
  `refresh_token` contents to the wrapper's zero-init, which the draft never
  states. The existing slot 409–434 contains the risk. Fix in the draft's
  text at the implement stage.
- **nit-6** — per-file item 4 ("**Field order changes**", draft 312–321) and
  delta (e) (draft 415–416) still present the token-body change as
  order-only; the value percent-encoding (`:`/`/` → `%3A`/`%2F`) changes
  too (harness 3). Fix in the draft's text at the implement stage.
- **nit-7** — draft 337–338 still cites "positivity, consent.h 249–250"
  where the clause spans 248–251 ("zero, negative, absent" on 248; the
  struct comment at 235–237), and the kit-CMake chain cite (draft 234–236)
  still attributes the fallback chain's steps to consent.h's documentation
  (the header documents existence and failure contract at 86–91, 100–102;
  the steps live in spec 611–616 and `csprng.c`). Fix in the draft's text at
  the implement stage. (The new major-1 text's own fresh cites use 248–250
  correctly, matching the review's span, as the fix report states.)

## nit-8 — new precision item found by this review: the amended `toInt()` gloss states Qt's rule as integrality alone

The amended row 380 and delta (c) gloss the mechanism as "Qt returns the
default unless the double is exactly integral". The true rule on the
project's Qt 6.11.1 (harness 1's grid) is: the value only when the double is
exactly integral **and within int's range** — `QJsonValue(2147483648.0)` is
exactly integral, yet `toInt()` returns 0, and 2^31 is the delta's own named
example. In delta (c) the gloss annotates precisely the out-of-range case, so
read as the general rule it would predict `toInt(2^31) = 2^31` and contradict
the same sentence's main clause ("returns the 0 default for the out-of-range
double") as well as the row's and the fixture's correct statements
(`toInt()` → 0). Nothing operative is wrong — every behavioral claim at
every site is correct and empirically verified, so this does not reopen
major-1 — and the gloss is transcription of the r1 review's own prose
(`04-pr-05.md` 201–203). **Ride-or-fix: fix in this draft's text at the
implement stage** — widen both glosses (draft 380 and 404–408) to "exactly
integral and within int's range", or reduce them to "Qt never truncates a
non-integral double and never narrows an out-of-range one; both take the
default".

## What verifies clean — the positive record

Beyond the findings: the whole touch and must-not-touch discipline, the
vendored-row file list against the tree (nine files, internal headers
genuinely required, tests and CMakeLists excluded, Oct 2–3 mtimes), the kit
CMake target's mirror of the library's own flags with `tp_forbid_network`
genuinely inert (top-level 48–54 early return; `bcrypt` matches nothing it
forbids) and no `enable_language` needed, the transitive header chain
(host 43 → 24 → kit 69–70) with the `secretstore.h` precedent, the gate
wiring (`verify.ps1` 159, sync-vendored 46's full-table iteration,
`ci.yml` 27, the bare-clone branch 218–247), the Risks 617–619 row closure
via the done-when checklist item, every existing-slot re-check claim tested
against the library's contracts (harnesses 3–4), the six remaining decisive
additive fixtures each failing on today's code or bytes, the byte-order
prefix assertions, the "deliberately does not do" paragraph (library
contracts stay in kvp-shared's two CTest binaries, 499–505), the done-when's
full shape, and the closing paragraph. The draft's structure still takes
exactly the cleared drafts' app-PR shape (Diet's `03-pr-04.md` section set,
verified) and ends `DRAFT_DONE`.

## Summary

| ID | Severity | Draft site | Finding |
| --- | --- | --- | --- |
| major-1 | — | resolved | The `bad_expires_in` row, delta (c), the relabeled fractional fixture, the new decisive over-`int` fixture, and the done-when call-out now state the true behavior and the real delta; all reproduced empirically |
| major-2 | — | resolved | The false "no delta" claim is gone; `+` → space sits in Behavior delta (f) with its route and its decisive owning fixture; empirically reproduced |
| nit-1 | nit | File touch list (draft 86) | Two-word comment edits exceed the entry's touch list; `sync-vendored.mjs` unnamed by 682–689 — ride |
| nit-2 | nit | Test re-check ranges (draft 462–463) | tst 628–669 covered by neither range — fix in this draft's text (implement stage) |
| nit-3 | nit | Behavior delta (b) (draft 402–404) | Over-long scopes were refused `bad_scope` today, not "accepted or carried" — fix in this draft's text (implement stage) |
| nit-4 | nit | Draft 107, 563, 628 | "singleTask" vs the manifest's `singleTop` (39) — fix in this draft's text (implement stage) |
| nit-5 | nit | Draft 338, 457–458 | Success-path `refresh_token` emptiness is the wrapper's zero-init duty, not a pinned library guarantee — fix in this draft's text (implement stage) |
| nit-6 | nit | Per-file item 4, delta (e) | The bodies' value percent-encoding changes (`%3A`/`%2F`) beside the order, unlisted — fix in this draft's text (implement stage) |
| nit-7 | nit | Draft 337–338, 234–236 | Citation-precision items (positivity clause spans 248–251; the csprng chain's steps live in spec 611–616, not consent.h) — fix in this draft's text (implement stage) |
| nit-8 | nit | Draft 380, 404–408 | The `toInt()` gloss omits the range condition (2^31 is exactly integral yet `toInt()` → 0 — the delta's own example); nothing operative wrong — fix in this draft's text (implement stage) |

Both majors are resolved in the amended draft's text, each exactly as the r1
ride-or-fix prescribed, and both resolve against empirical re-verification
run by this review rather than the fix report's word. The seven r1 nits
stand unresolved by design at the severity this review's own checks support,
now joined by one transcription-level precision nit in the new text. Nothing
blocks the wave: the implement stage owns nit-1 and the draft-text fixes for
nits 2–8.

NO_MAJOR_ISSUES
