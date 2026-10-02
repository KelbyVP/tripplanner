# Spec fix r2 — AWT Memories Capture v2 (applies `04-spec-review-r2.md` into `05-spec.md`)

This is the fix report for the r2 spec round. The r2 verdict was **Open: 1 (0 Major / 1 Minor / 0 Nit)** with "Majors: None" — so there were **zero Majors to apply**; the mandate resolves to the review's single open item, Minor 7. Per the review's own closing line — "a fix-r2 applying item 1 is a pure §1.1/§1.3 re-measure and moves no contract text" — the fix re-measures the git state on disk today (2026-09-23) and re-pins `05-spec.md` §1.1 and §1.3 row #91, plus the amendment records (header table, §12 item 7). Everything else in `05-spec.md` carries over from `03-spec.md` verbatim.

## What the review asked (Open item 1, Minor)

Quoted from `04-spec-review-r2.md`: "Re-measure §1.1's git-state block (tips, version lineage, tree cleanliness), correct the `bb404a47` 'docs-only' label (it carries `SettingsModel.cpp`/`AppFrame.qml` code), and repoint §1.3 #91's '`app/CMakeLists.txt:314` pins 0.6.6' parenthetical — or re-date the paragraph with the same-day movement noted."

Both halves were done: the §1.1 block was re-measured and re-pinned (not merely re-dated), the label was corrected, and the §1.3 parenthetical was repointed.

## Re-measure performed for `05-spec.md` (2026-09-23, this sandbox)

| Fact | 03-spec / fix-r1 said | Measured now | How |
|---|---|---|---|
| `master` tip | `b41449e9` (2026-09-20) | `ea360cf4` (2026-09-23 05:51 −0700, "skin category map: publish report") | `git log -1 master` |
| `tp-2-emergency-sheet` tip | `bb404a47`, parent `c2c51289` | `ea360cf4` (same tip as `master`); chain `ea360cf4` → `9d848b38` → `0e3e76f0` → `bb404a47`, `c2c51289` below it — the parent relation held | `git log --oneline -6 tp-2-emergency-sheet` |
| `b41449e9` distance | (tip, per 03-spec) | Six commits back (`git rev-list --count b41449e9..master` = 6); r2's prose said seven — recorded as measured (6), with a count note in `05-spec.md` | `git rev-list --count` |
| `bb404a47` label | "a docs-only skin-category-map commit" | **False** — carries code: `client/SkinCategoryMap.cpp/.h` (+232/+101), `client/SettingsModel.cpp/.h` (+85/+84), `client/qml/SettingsScreen.qml` (+209), `app/qml/AppFrame.qml` (+17), `client/CMakeLists.txt`, `client/tests/tst_skin_category_map.cpp`, `app/tests/qml/tst_shell.qml` | `git show --stat bb404a47` |
| Version lineage | 0.6.6 the last string in any local ref (`app/CMakeLists.txt:314`); last bump commit 0.6.3 (`29cf0310`) | `master` and `tp-2-emergency-sheet` pin `QT_ANDROID_VERSION_NAME "0.6.12"` at `app/CMakeLists.txt:314`, from `9d848b38` "version bump: 0.6.12 (versionCode 612)" (2026-09-23 05:43 −0700; 3 insertions across two CMakeLists files); the other five local branches still pin 0.6.6; last bump commit is 0.6.12 | `git show <branch>:app/CMakeLists.txt` ×7; `git log --grep 'version bump'` |
| Tree cleanliness | "the clean working tree" | Not clean: 17 modified files + untracked emergency/PB work (incl. `docs/access-control-contract.md`, `host/pb_migrations/020_phase1_schema.js`) and TP-1…TP-18 review docs under `docs/reviews/`; working-tree `app/CMakeLists.txt:314` reads 0.6.12 | `git status --porcelain` (45 entries) |
| Access-control cites | :328/:329/:340/:361–363 | Still resolve in the modified file (edits add Brief-20/TP-18 rows around them; no citation drift) | `sed -n '328p;329p;340p;361,363p' docs/access-control-contract.md` |
| Operative conclusion | 0.6.9–0.6.11 GitHub-side Memories UI absent from every local ref | Re-measured true: `client/qml/MemoriesScreen.qml` = 153 lines, zero take/filter rows in all seven local refs; no `oauth` / `google_drive` / `Google Drive` / `PermissionController` anywhere under `client/` | `wc -l` + content grep over `client/` |

The r2 review's "why this is not a Major" framing survives the re-measure: the three new tip commits are skin-map wave docs, a settings control, and a version-string bump — none touches capture or Memories — and the 0.6.7–0.6.11 build lineage (the artifact Kelby judged) remains GitHub-and-phone only.

## Applied into `05-spec.md`

| Spot in 05-spec | Change |
|---|---|
| Header | Status line: "05 — the full 03-spec, amended per `04-spec-review-r2.md` (Open 1 — 0 Major / 1 Minor / 0 Nit; the one Minor applied, re-measured 2026-09-23). Supersedes `03-spec.md`." Plus an "Applied from review r2" table (0 Major / 1 Minor / 0 Nit) and the 6-vs-7 commit-count note. |
| §1 intro | Re-measure parenthetical extended: r2 git-state Minor re-measured the same day; §1.1 and §1.3 row #91 carry the fresh pins. |
| §1.1 | The stale tips/lineage bullet replaced by three bullets (tips/chain/corrected `bb404a47` label; 0.6.12-vs-0.6.6 lineage with the 0.6.12 bump commit named; 17-file dirty tree with the access-control cite spot-check). The GitHub-only bullet amended (the local 0.6.12 bump is a version string, not one of the 0.6.7–0.6.11 builds). New bullet: the operative conclusion re-measured true (153-line `MemoriesScreen.qml`, no take/filter rows in any local ref; no OAuth/Drive/`PermissionController` under `client/`). |
| §1.3 row #91 | Parenthetical repointed: "No local ref carries a 0.6.9–0.6.11 version bump; `app/CMakeLists.txt:314` pins 0.6.12 on `master`/`tp-2-emergency-sheet` and 0.6.6 on the other five branches — the 0.6.9–0.6.11 builds remain GitHub-and-phone only (§1.1)." |
| §12 | Item 7 added, recording the r2 amendment: zero Majors, the Minor fixed, no contract text moved. |
| Everything else | Carried over from `03-spec.md` verbatim (§1.2, §1.2-bis, §1.4, §1.5, §2–§6, §7–§11, §12 items 1–6, the r1 amendment table). |

## Guards held (checked, not assumed)

- **No Drive policy invented.** §1.4 items 3–5, §3's Drive non-goal, and §10's "not open" list are verbatim from `03-spec.md`; the exporter stays TDD-01 C27, unbuilt; no new Drive/OAuth text anywhere.
- **Fail-closed not weakened.** §8 is verbatim; `ScreeningService::ready()` remains the only author of `shareDayEnabled`; Brief 19 K3/K4 quotes untouched.
- **No second `CaptureIndex`.** The seam lock / K33 / K14 language is verbatim; nothing under `client/memories/` is proposed; no sidecar text changed.
- **No implement.** This job wrote only `05-spec.md` and this report — no code, no PR, no publishing. §11 remains plans only.

## Status

- Applied: Open item 1 (Minor 7) — done, re-measured on disk 2026-09-23.
- Majors from r2: none existed; none applied (nothing to apply).
- Open after this fix: **0**, pending r3 verification of this document and `05-spec.md`.
- Implement remains blocked until Kelby says so.
