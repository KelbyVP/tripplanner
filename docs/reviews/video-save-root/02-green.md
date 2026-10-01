# video-save-root / 02-green

`01-red.md` was read first: it exists and ends `FLEET_DONE`, so the green phase
ran. Same layout as 01-red: `D:\projects\TripPlanner` maps to
`/home/kelby/projects/TripPlanner`; the work is in worktree
`/tmp/opencode/wt-video-save-root` on branch `fix/video-imagereader-0629`
(3a1f6e30, uncommitted red-phase test on top). Main tree `git status
--porcelain` shows **0 modified or staged tracked files**; the only entries are
untracked `docs/reviews/*` reports left by earlier fleet jobs (this report
joins them). Nothing was reset, restored, or cleaned. No adb, no phone, no
device log. Nothing committed, pushed, merged, or published.

## The change: only the condition the failing test names

The failing assertion names one condition: `pendingStop()` stays true after the
recorder reached StoppedState because nothing ran `Impl::harvest()` - the only
async-leg park-clearing code, callable only from the `recorderStateChanged`
/`actualLocationChanged` callbacks and guarded by `if (harvested) return;`
before `pendingStop = false`. The fix makes the park resolve once the recorder
has stopped, via the seam's own harvest verb - `takePending()`, whose contract
(CaptureSources.h) is "pulls the finished MediaTake and clears the park" -
mirrored in three places, and nothing else:

1. `client/capture/CaptureSession.cpp:606` - the saving tick now gives
   `takePending()` its contract pull while parked, before counting the
   backstop; a delivered take goes to `finishHarvest` instead of riding to
   `abort()`.
2. `client/capture/QtMediaSource.cpp:975` (`QtMediaSource::takePending`) - the
   device mirror: when parked and `recorder->recorderState()` is already
   StoppedState (the silent-finalize case, no callback fired), run
   `Impl::harvest()` once, then the normal delivery path.
3. `client/tests/tst_capture_video.cpp` - `SilentlyFinalizedSource::takePending`
   mirrors the fixed real source (parked + finalized clears the park exactly as
   the fixed `harvest()` does); the red phase froze it in the pre-fix shape
   ("refuses while parked, exactly as the real source does"), so the model had
   to move with the condition it models. Test assertions untouched.

No second theory: the backstop numbers, `abort()`, the kind table, the
first-use law, and the index commit law are untouched.

## Build

Qt 6.11.1 gcc_arm64 kit (`~/Qt/6.11.1/gcc_arm64`), Ninja, offscreen, existing
configured build dir `_work/build-vsr`. `tst_capture_video` and
`tst_qt_capture_sources` (the target that compiles `QtMediaSource.cpp` against
Qt6::Multimedia) both build clean. BUILD_NOT_RUN does not apply.

## Re-run of that same test - real output

Red baseline reproduced first (unmodified red state): FAIL at
`tst_capture_video.cpp(908)` after the full 40 s window (40032 ms) - the
backstop ride. After the change, the named condition demonstrably resolves: the
same test reaches the commit in ~100 ms, passes the `listVisible().size() == 1`
pin (908) and the no-`timedOut=1` pin, and `tst_qt_capture_sources` stays 25
passed, 0 failed. Full `tst_capture_video` suite: 33 passed, 1 failed - every
pre-existing pin still green. The 1 failure is that same test, now past the
named condition, on an assertion the failing assertion never named:

```
FAIL!  : TstCaptureVideo::stoppedClipWithUnresolvedParkMustStillCommit() Compared values are not the same
   Actual   (h.cap.toast())                : "Saved to you only."
   Expected (QStringLiteral("Video saved")): "Video saved"
   Loc: [/tmp/opencode/wt-video-save-root/client/tests/tst_capture_video.cpp(925)]
Totals: 33 passed, 1 failed, 0 skipped, 0 blacklisted, 61144ms
```

## Why no PASS line can be pasted

The remaining failure is the first-use sentence law, not the named condition:
the ParkedHarness's fresh app state makes this video commit the app's FIRST
commit, and `commitTake` replaces the kind sentence with "Saved to you only."
on the first commit. That law is pinned by other green tests
(`tst_capture_controller.cpp:160`, `:188`) and by this file's own convention -
`emptyPosterPayloadLaw` pre-warms with a voice take and comments "First commit
in this fresh root is the first-use sentence, so spend it on a voice take" -
a step the red-phase test omits. Making the test pass would require changing
that second condition in production (breaking other pins) or redesigning the
red phase's fixture beyond the named condition.

The next assertion (926, `QFileInfo::exists(clip)`) is unpassable regardless:
a successful commit of the seam-lawful `tempPath` take relocates the clip by
rename - pinned in this same file at 577-580 ("commitFile must rename the temp
away"), so after the commit the original clip path cannot exist. The red run
stopped at 908 and never reached 925/926. No change bounded to the condition
the failing test names can make this test pass; per the fences I stop here
rather than add a second theory. The three-file diff is left uncommitted on
`fix/video-imagereader-0629` per the fences.

FLEET_NOT_DONE
