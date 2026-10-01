# wave-awt-media-capture-seam — 02 spec review r4 (adversarial re-review after fix-r3, hash-gated)

Reviewed: `docs/reviews/wave-awt-media-capture-seam/01-spec.md`.
Basis: this round is hash-gated per the r4 prompt. Working tree HEAD `76868cc8`, `feat/awt-memories-post-save-empty` tip `5ab15c3f` (both verified present locally; identical tips to r3's round). The brief (`00-brief.md`) remains absent; the prompt's six must-define items remain the only authority.

**Verdict stated first: NO-OP AGAIN. The fix-r3 pass left no trace — the third consecutive silent no-op. `01-spec.md` is byte-identical to the pre-fix-r3 baseline.**

---

## Hard-fail gate (measured this round; any failure ends the review before majors)

1. **`01-spec.md` exists and is non-empty** — PASS. 227 lines, 26,982 bytes.
2. **SHA256 gate — FAIL → verdict NO-OP AGAIN.** `sha256sum` of the current `01-spec.md` is
   `3933c224434133319489ee9b6804b89157d29f4a9522cfe9b0e8f7beb328c95f`,
   byte-identical (case-insensitive match, full digest) to the pre-fix-r3 baseline recorded by the overnight watch. Note: the baseline file `01-spec-pre-fix-r3.md` itself is not present on disk (tree-wide search finds nothing), but the prompt's recorded baseline digest is decisive on its own — the gate does not depend on reconstructing the file.
3. **End marker — FAIL.** The required `FL_AWT_MEDIA_SEAM_SPEC_FIX_R3_DONE` is absent from the file and the review directory. The file still ends (line 227) with the original `FL_AWT_MEDIA_SEAM_SPEC_DONE`.
4. **Fix-r3 change log — FAIL.** A tree search of the review directory finds no "Fix-r3" text and no M1–M6 change-log bullets anywhere. The spec's final sections are unchanged (§8 PR stack, §9 must-define coverage, hard locks, original marker).

Three of four hard gates fail. Per the r4 prompt, majors are **not scored**.

**Verdict: NO-OP AGAIN. 0 of 6 majors closed (third consecutive round; majors unscored per hard-fail gate).**

---

## Corroborating no-op evidence (none inferential)

1. **The file predates every review.** `01-spec.md`'s last modification is 21:25; r1 wrote at 21:39, r2 at 22:04, r3 at 22:33. No edit has touched the spec since before the first re-review — three fix passes have elapsed since that mtime.
2. **The hash gate subsumes passage checks.** Byte-identity to the pre-fix-r3 text guarantees every passage r1/r2/r3 located is still present verbatim. Spot re-measurement this round confirms it: the two-outcome parking sentence (§2.1, `01-spec.md:39`), the "asks the source whether a rescue exists" hook (§3.1 item 9, `:104`), the single grandfathered "one allowed kind leg there" (§3.2, `:115`), §5's "never a target" fourth-kind sentence (`:150`), §6.2's "must fail before their seam moves" (`:175`), §7.2's "or both" (`:194`), §8 PR 5's "Done-when device items" (`:210`), and §2.5's mixed-basis commit row with the photo-only timed-out "Camera stalled" leg (`:85`).
3. **No fix artifact exists.** The directory still contains exactly the spec and review files r1–r3 — no fix record of any kind.

---

## Major status — not scored; all six remain open

Because the text is byte-identical to what r3 measured and re-confirmed by fresh measurement on the same branch tips (`5ab15c3f` / code `ae313142` recorded there), M1–M6 carry forward **open at full strength**. The exact text still wrong, at current line positions measured this round:

- **M1** — §3.2 `:115` still names only the voice transcript leg ("…as the one allowed kind leg there"); the r1-required exhaustive kind-leg inventory with per-leg owner/migration rows is absent. The four contested legs (`commitTake`'s `kVideo` toast leg, the session-side `kPhoto` rescue guard, `finishHarvest`'s photo-only timed-out wording, the voice leg) stand as r3 measured them.
- **M2** — §6.2 `:175` still demands "must fail before their seam moves" red-first; no mutation-based red protocol exists, and PR 3 remains test-only, so both new tests still pass on arrival.
- **M3** — §2.1 `:39` still makes `false` "ambiguous between *refused* and *parked*"; no third parking leg, no post-park failure truth table (empty `takePending`, empty poster, 0 duration, EXIF splice, `tempPath` relocation, `commitFile` partial failure).
- **M4** — §2.5 (`:85` area) still has no recording-state Close row; §4.6 (`:140–141`) still frames dismiss-during-saving as *the* asymmetry; §6.2 step 3 still exercises only saving windows.
- **M5** — §6.1 (`:163–171`) still has exactly nine code/test checkboxes; PR 5's "Done-when device items" (`:210`) still closes checkboxes the spec does not contain; no rebase/re-measure or falsifiable kind-table artifact item.
- **M6** — §5 `:150` still says a fourth kind is "a `MediaKind` row + table rows + a source-impl section, never a target", contradicting the `retryStill` precedent (a new default-false verb); §2.1 still has no entry rule for new verbs.

No new fix ticket is filed here, per the r4 prompt — the overnight watch files that.

---

## What r4 concludes

Three consecutive no-op fix rounds (r1, r2, r3), now proven by hash rather than passage inspection: the "fix" passes are not modifying the file at all. The wave must **not** advance to `03-pr-drafts`. The blocking condition is unchanged and is the simplest possible one: `01-spec.md` must actually change — carry the fix-r3 change log with M1–M6 bullets, append the `FL_AWT_MEDIA_SEAM_SPEC_FIX_R3_DONE` marker, and land the per-major edits r1–r3 specified — and only then run a re-review. A byte-identical file can never close a single major, and a hash gate will catch it every time.

FL_AWT_MEDIA_SEAM_SPEC_REVIEW_R4_DONE
