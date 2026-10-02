# wave-awt-media-capture-seam — 02 spec review M1-narrow (targeted re-review of §3.2 / §3.2b only)

Reviewed: `docs/reviews/wave-awt-media-capture-seam/01-spec.md` (hand rewrite + `m1-narrow-l7-l10` patch, 2026-09-25 00:20 PT per `_m1-narrow-hash.json`).
Basis: every load-bearing cite re-measured on THIS tree against `feat/awt-memories-post-save-empty` tip — verified locally as `5ab15c3f363f4fec3bda6536448357aa93bd7a7f` via `git rev-parse` — using `git show` of `CaptureSession.cpp`. Scope is the hand-r2 narrowed M1 residual only; M2–M6 were not reopened (see regression check below).

## Sync gate: PASS

| Check | Result |
|---|---|
| sha256 of `01-spec.md` on this tree | `3d6a7a887796bb50eb2eaaf6bfcdb8c4c6b0c5dddda197e117cd3586c5ce2504` — **equals** required hash ✓ |
| Must NOT equal hand-rewrite hash | ≠ `d14897cb3d0e4c0d2ed0c3005864b9271cbdac87072d28b40b81d417e80bb431` ✓ |
| Must NOT equal baseline | ≠ `3933c224434133319489ee9b6804b89157d29f4a9522cfe9b0e8f7beb328c95f` ✓ |
| Marker | `FL_AWT_MEDIA_SEAM_SPEC_M1_NARROW_PATCH` present (line 265) ✓ |
| L7–L10 rows present | §3.2 lines 127–130 ✓ |

Patch scope verified by diff against `01-spec-pre-m1-narrow.md`: the only edits are the M1 change-log entry (line 7), §3.2 (L3 scope note + `~:432` cite, new L7–L10 rows, new end-state block, corrected closing checkbox line), §3.2b "Video commit metadata" row, §6.1 migration checkbox (+L7/L8/L9), §8 PR 2 row (+L7/L8/L9, "L10 stays allowed"), and the end marker. Nothing else moved.

## Verdict

**M1: CLOSED.** All three hand-r2 residual items are delivered and re-measured. The §3.2 exhaustiveness claim is now true against tip `5ab15c3f`. M2–M6 show no regression from the patch. Per the wave rules, an all-CLOSED spec review means the filer may proceed (no STOP, no auto-fix needed).

---

## M1 re-score — CLOSED (with re-measured cites)

Hand-r2 residual item 1 — five uninventoried spine branches — resolved by rows L7–L10 (§3.2 lines 127–130), each verified against the measured tree:

| Hand-r2 leg | New row | Law delivered | Re-measured cite (tip `5ab15c3f`, `CaptureSession.cpp`) |
|---|---|---|---|
| `commitTake` videoPath selection | **L7** | **Migrate in PR 2:** drive path selection from filled `MediaTake`/tempPath; "L3 does **not** deliver this; L7 is the owning migration" | `const bool videoPath = kind == kVideo && !take.tempPath.isEmpty();` — **exact :326** |
| `commitTake` duration/poster clamp | **L7** (same row) | same field-driven migration owns it | `if (kind == kVideo) { row.durationMs … clamp ≤ 180000 / ≥ 0; poster = take.poster … }` — **exact :398–409** |
| `commitTake` success-sentence chain | **L8** | "whole outcome chain becomes kind-sentence table lookup (not L1/L6 only)" — exactly the scoping hand-r2 offered as sufficient | chain: `kVoice` → "Voice saved" (:434–435), `kPhoto` → "Photo saved" (:436–437), else → "Video saved" (:438–439); row cites `~:434-438` — accurate under the `~` drift convention (dispatch conditions at :434/:436/:438) |
| `finishHarvest` cameraKind | **L9** | replace with kind-table `isCameraKind` for back-state + empty-take UI; "L6 still owns refusal *wording* only" — correctly separates the state outputs (unowned before) from the wording (already L6) | `const bool cameraKind = kind == kPhoto \|\| kind == kVideo;` — **exact :580**; drives `back = cameraKind ? m_afterSave : kIdle` (:581) and empty-take `kPreview` vs `kDenied` (:586–588), wording ternary at :596–597 |
| `closeCamera` photo-only saving discard | **L10** | **Allowed** — deliberate per §4.6/§2.5, row points at the rationale, §7 holds the change decision | `if (m_state == kSaving && m_saveKind == kPhoto)` — **exact :645** → "Capture discarded" (:658); §4.6 and the §2.5 "Close during saving" row both exist as cited |

Hand-r2 residual item 2 — §3.2b video-commit law undelivered by L3's scope — resolved: §3.2b "Video commit metadata" now reads "Field-driven, not `kind ==`, after **L3 + L7** migrations (L3 = clip-limit toast only; L7 = `videoPath` + duration/poster)" (line 148), and L3's own row adds "Scope is **toast only** - not the whole `commitTake` video selection (see L7)" (line 123). Measured L3 toast condition at **:432** matches the new cite. Every `kind ==` touchpoint of video commit metadata (:326, :398–409, :432) now has a delivering PR 2 migration row, so the law column is no longer a claim without a carrier.

Hand-r2 residual item 3 — false end-state sentence — resolved: the old "After PR 2, the only remaining intentional kind legs … are L4 and whatever the kind-sentence table lookup replaces for L1/L6" is deleted and replaced by the end-state block (lines 132–136) that partitions **all** of L1–L10 honestly: L4 stays an explicit voice post-commit call; L10 stays the deliberate photo-only branch; L1/L6/L8 become table lookups; L3/L7/L9/L2/L5 migrate off raw `kind ==`. The closing line also states the static check fails only on **new** legs with L1–L10 as the blessed set — which closes hand-r2's consequence argument (pre-existing legs persisting unblessed): they are now each blessed with an owner or a scheduled migration.

Consistency knock-ons verified: §6.1 checkbox (line 199) and §8 PR 2 (line 243) now both include L7/L8/L9 — the PR stack delivers exactly what the inventory schedules, and M5's honesty requirement stays intact. L2's residual cite (`rescue` branch, measured `m_saveKind == kPhoto && … retryStill()` at :559–560, `m_stillRetried` one-shot) is unchanged and still accurate.

Exhaustiveness sweep (adversarial, beyond hand-r2's list): remaining kind-shaped branches in the measured file — "Need the mic" (:493), "Need the camera" (:633, :698, :742) — are arm/permission refusals inside the entry verbs (`startVoice` / `takePhoto` / `startVideo`), not §3.1 spine items 1–9; their wording is L6's kind→sentence-table domain, already inventoried and scheduled. **No additional uninventoried spine kind-branch exists at tip `5ab15c3f`.**

## M2–M6 regression check (per scope rule)

Diff shows no edits to §2.1/§2.6 (M3), §2.5/§4.7/§7 (M4), §6.2/mutation protocol (M2), §5/§2.1 entry rule (M6). The only §6.1/§8 edits extend the PR 2 migration list to match the new inventory rows — consistent with, not regressive to, M5. **M2–M6 remain CLOSED.**

## Nits (none blocking; no refile required)

1. L8's cite `~:434-438` could read `~:434-439` (final `setToast` at :439) — the `~` drift convention and symbol-level description make this harmless.
2. L10's "Capture discarded" sentence (:658) could be named in the row's location cell for grep-ability; the §4.6 pointer already carries the semantics.

## Filer instruction

M1 is CLOSED with cites; no STOP, no auto-fix job. Spec `01-spec.md` (hash `3d6a7a88…`) is cleared to advance to the next wave stage (03-pr-drafts) per the wave order in `00-brief.md`.

FL_AWT_MEDIA_SEAM_SPEC_REVIEW_M1_NARROW_DONE
