# TP-21 Wave 2 Spec Adversarial Review — r1

| Field | Value |
|---|---|
| **Subject** | `docs/reviews/wave-memories-capture-spec/01-spec.md` (TP-21 Memories: capture, browse, share) |
| **Reviewed against** | Brief 15 (capture), Brief 18 (Memories tab), Brief 19 (screening), product-spec §10.7, access-control-contract §7.4, and the built seams in `client/capture/`, `client/memories/`, `client/screening/` |
| **Verdict** | One **major**; six **minors/nits**. The spec is otherwise unusually faithful to the briefs and the code. |
| **Date** | 2026-09-22 |

## Summary

The spec correctly pins the spine the attack list worried about: one capture host (§5.1, no second
stack), one `CaptureIndex` (§5.3), a fail-closed share gate read straight from
`ScreeningService::ready()` (§5.6), `screened=false`/`screen_state=unscreened` treated as "not
classified" rather than clean (§6), no invented diary/occasion writes, no Client Network, and a
bounded filter set. All of these are confirmed against the built code, and none of them is a
finding. One structural defect survives: the spec is advertised as execute-ready end-to-end
("take → stamp → list → open → filter → share"), but the share flow it binds never produces a
promotion. The gallery the spec names — Brief 19's `ScreeningViewModel` — ends at
`overrideHeldBack`/`undoOverride`/`clear` (ScreeningViewModel.h:152-154) and the page it drives only
returns via `onBackRequested` (AppFrame.qml:381); no promote/confirm operation exists on any
ViewModel, and the spec never names the seam that copies a day's approved rows into the shared
scope. Section 9 PR 6 claims "promotion copy" is in scope but leaves the operation unnamed
(01-spec.md:287), and the flow diagram stops at the gallery. That is the one place an implementer
must re-derive a contract the spec promised to name, and it is the highest-risk screen in the
product.

---

## Findings

### MAJOR

#### M1. The share flow terminates without a promotion seam

The spec claims to bind "take → stamp → list → open → filter → **share**" and names its §9 PR 6
"Share promotion … default-deny, promotion copy", but it never names the operation that turns an
approved, screened day into a shared-scope copy.

- The gallery the spec points at is `ScreeningViewModel` (Brief 19 PR 5/6). Its public mutations are
  `screenDay`, `screenAll`, `clear`, `overrideHeldBack`, `undoOverride` — there is **no promote, no
  confirm, no "share these"** method (ScreeningViewModel.h:144-154).
- The gallery page (`ScreeningScreen` in AppFrame.qml:366-383) runs the screen on open and returns on
  `Back`. Nothing after the gallery advances a `Proposed` row (or an overridden `Held back` row) into
  a shared scope.
- access-control-contract §7.4 says promotion **copies** into `published_media` (T1) and §7.4's
  "trap" requires the copy to carry its own file. That copy is server work, but the client still has
  to author it: choose the day's proposed set, decide the target scope, drive the copy. The spec
  leaves all of that unstated.
- The one line that names a promotion gate is `CaptureIndex::canPromote(id)` / `setScreenVerdict`
  (01-spec.md:104), and those exist (`CaptureIndex.h:113,124`). `setScreenVerdict(s)` is what makes
  `canPromote` true (`ScreenVerdict` on the row, `ScreeningViewModel.cpp:326` calls `setScreenVerdicts`
  at promotion time). So the *gate* is fully specified and tested — but the *act* that uses the gate
  is not. An implementer reading §5.6 → §9 PR 6 gets a gate with nothing behind it.

Why it is major, not a nit: this is the fail-closed screen the whole ticket exists to protect
(product-spec §10.7: "the cost of one mistake is permanent"). An execute-ready spec must name the
promotion seam so the implement slice does not re-derive it, and it must say explicitly whether the
copy is in TP-21 at all. Right now PR 6's "ships" column (01-spec.md:287) says "Fail-closed share,
stays disabled when not ready" — it does not promise the copy lands, which reads as either a silent
scope cut or an unplanned re-derivation. Name the operation (e.g. a `promoteDay(day, scopeId)` on the
gallery or Memories VM, driving `canPromote` + the copy) or strike "promotion copy" from PR 6 and
state the copy is a later PR. Do not leave the reader guessing.

---

### MINOR / NIT

#### N2. Done-when item 2 asserts `coords` on *every* take, contradicting §5.2 / Brief 15 K23

01-spec.md:71-73 ("Every take stamps … `coords` …") vs 01-spec.md:140-141 and Brief 15 **K23**
("If the permission is denied or the fix is older than 120 s, omit `coords`"). A test written
literally from the done-when will fail by design on a device without a fix. The done-when should say
"`coords` when the fix is fresh and permitted, omitted otherwise" — or the two claims will send the
implementer after a contradiction. This is the sharpest "location/time stamp gap" in the doc.

#### N3. `portName` is not a `CaptureRecord` field (§5.2)

01-spec.md:139 says `setDayStamp` fills `day_date`, `day_id`, `portName` from the visible day. The
ledger has no `portName`; the row carries `portAt` (and `placeName`) — `CaptureIndex.h:38,44`. The
spec is fine to reference `DayIdentityRow.portName` as a *source*, but it should state it lands in
`port_at`. As written, an implementer will look for a field that does not exist.

#### N4. Done-when item 7 is a tautology, and no done-when covers promotion completion

01-spec.md:85 ("Required spec sections 1–9 exist and are non-empty") asserts the document's own
existence, not a behavior. It adds nothing a gate can check, and it is the only done-when touching
the share side that is not about the gate. The gap M1 names (promotion completes) has no done-when
at all. Replace the tautology with a testable statement (e.g. "a screened day's proposed set can be
promoted to a target scope, and the copy carries its own file token"), or fold the promotion
statement into the share done-when item at 01-spec.md:81-84.

#### N5. The §5.6 share flow does not restate the §10.7 "never argues twice" override boundary it depends on

The spec's §5.6 step 4 and §6 lean on the override being single, "stated once, never argued twice"
(which the code honors: `overrideHeldBack` is idempotent and silent, ScreeningViewModel.cpp:270-286).
That is correct, but the spec's own risk table (01-spec.md:267) still leaves "bulk override" open to
Kelby while the flow assumes there is none. Not a defect in behavior — the code already refuses bulk
override — but the spec should mark the "no bulk override" decision as locked, not open, so PR 6 is
not planned against a policy the next reader might treat as revisable.

#### N6. The filter section relies on Brief 18 K27 for the one-scope guard by reference only

§5.5 (01-spec.md:184) correctly says "one scope answers; results never merge across scopes" and
points at **K27**/K36. For a join spec that is acceptable, but the person-search guard is the one
place a "filter that leaks private rows" could actually bite (an over-merged face match reports a
person appears in a scope the searcher cannot open — Brief 18 K27 rationale). One sentence restating
that the search reads one scope's matches and one scope's media would make §5.5 stand alone. Nit.

#### N7. `ScreeningService::ready()` is not "the only author" of `shareDayEnabled` in the strictest reading (§6)

01-spec.md:222 says `ScreeningService::ready()` is "the only author" of `shareDayEnabled`. The code
is `m_screening && m_screening->ready()` (per HANDOFF.md:115), i.e. `ready()` *is* the only predicate
and the null-check is not a second author. So this is accurate — but worth noting the spec's own
§4 row also exposes a composition-root setter (`setProductionScreening`, MemoriesViewModel.h:256)
that is the *installer*, not an author. Fine as written; nit only because a reader could confuse the
installer with a second opinion, and the spec does not draw that line.

---

## Grading summary

| # | Finding | Severity |
|---|---|---|
| M1 | Share flow has no promotion seam; the gallery terminates, §9 PR 6 names the copy but not the operation | **Major** |
| N2 | Done-when asserts `coords` on every take vs §5.2/K23 optional — contradiction | Minor |
| N3 | `portName` referenced but `CaptureRecord` carries `portAt` | Nit |
| N4 | Done-when item 7 is a tautology; no done-when covers promotion completion | Minor |
| N5 | "No bulk override" is left open to Kelby in the risk table while the flow assumes it | Nit |
| N6 | Person-search one-scope guard is reference-only in §5.5 | Nit |
| N7 | `ready()` as sole author vs the installer seam not drawn apart | Nit |

## What was checked and cleared (no finding)

- **Second capture stack:** forbidden (§5.1) and confirmed absent; `MemoriesScreen`/`MemoriesViewModel` host no capture (`MemoriesViewModel.h` has no capture UI slots; Brief 15 K17 + Brief 18 K20). Not a finding.
- **Share without `ScreeningService::ready()`:** the gate is the sole predicate (`MemoriesViewModel::shareDayEnabled()` = `m_screening && m_screening->ready()`; `shareDay` refuses when shut). Cleared.
- **Treating `screened=false` as clean:** cleared — both §5.6 and §6 hold `unscreened` ≠ clean, matching Brief 15 K10 and the `canPromote` gate (`CaptureIndex.cpp:98-103`). Cleared.
- **Invented diary events:** §2 and §6 explicitly forbid occasion/occasion-diary writes and make `note` ingest-only (Brief 18 K26). Cleared.
- **Client Network:** §2 non-goal + §6 rule 3, matching `tp_forbid_network` and Brief 18 K6/K7. Cleared.
- **Scope accidents:** default-deny write rule restated (§6 rule 1), promotion is a copy (access-control §7.4). Cleared.
- **Talk/photo/video without CaptureIndex writes:** §5.1 lists real `CaptureController` Q_INVOKABLEs (`startVoice`/`takePhoto`/`startVideo`, CaptureController.h:62-68) and §5.3 routes them into the ledger via `commitFile`/`append`. Cleared.
- **Captions/filters/word budget:** role list in §4 matches `MemoryListModel` exactly; budget and reused strings match Brief 18 K10. Cleared.

## Conclusion

M1 must be resolved before this spec is execute-ready for the share slice: name the promotion
operation (or explicitly scope the copy to a later PR). N2 should be fixed in the same edit because
it is a self-contradiction in a testable done-when. The remaining items are wording. Do **not**
implement or touch TP-19 publish — this is review only.
