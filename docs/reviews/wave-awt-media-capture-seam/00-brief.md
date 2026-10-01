# wave-awt-media-capture-seam — overnight brief (Kelby 2026-09-24 ~20:38 PT)

## Ask
Picture capture is mid-flight (post-save-empty implement on spark/feat/awt-memories-post-save-empty). Do not wait to design the shared media seam. Turn capture into a modular system with one shared interface so picture, video, and voice recordings are adapters behind the same seam. Land picture against that seam first; then video; then voice. Fleet/Door wave only. Keep Cody token burn low (Sparks do the heavy lift).

## Product
TripPlanner AWT Memories capture (`client/capture/*`, `client/qml/capture/*`). Existing `MediaSource` / `CaptureSession` already has takePhoto / startVideo / startVoice — evolve into an explicit shared seam, do not invent parallel stacks.

## Wave order tonight
1) Land post-save-empty picture reliability (separate tickets in wave-awt-memories-post-save-empty).
2) This wave: 01-spec → 02-spec-review loop → 03-pr-drafts → 04-pr-review loop → 05-implement (picture adapter on seam) → 06-code-review.
3) After picture+seam clears: file follow-on implement for video, then voice (same seam). Do not wait on Kelby.

## Hard locks
- TripPlanner only. No Spark want-*/compose/reload. Door: priority + difficulty only (no assigned_model, no prefer=*).
- No surprise channel publish; open draft PRs; merge only when review clears and Dad verify-ui green.
- Tests before flourish. Match existing capture patterns.
