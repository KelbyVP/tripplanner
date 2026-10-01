# video-save-root / 01-red

Branch `fix/video-imagereader-0629`. The name did not exist anywhere (no local
branch, no remote ref, no worktree held it), so it was created from
`origin/master` at `3a1f6e30022a26564dee74c52094b1ec30544883` - the
`fix/phone-open-video-0628d` tip the channel master points at - in worktree
`/tmp/opencode/wt-video-save-root`. Nothing was committed, pushed, merged, or
published.

Tree state: `D:\projects\TripPlanner` maps here to
`/home/kelby/projects/TripPlanner`. `git status --porcelain` shows **0
modified or staged tracked files**; the only entries are untracked
`docs/reviews/*` reports left by earlier fleet jobs (this report joins them).
Nothing was reset, restored, or cleaned. No adb, no phone, no device log.

## The drop, and the condition that keeps `pendingStop` true after Stopped

Observed device order: recorder state becomes Recording, duration advances,
the recorder reaches StoppedState within a tenth of a second of stop, then
about 15 s later the session logs `capture take lost kind=video timedOut=1`.
That line is `finishHarvest({}, true)` (`client/capture/CaptureSession.cpp`
:649 at this tip), reached only from the saving tick's parked branch
(`onCaptureTick`: while `m_media->pendingStop()` counts `m_saveTicks` to
`CaptureKindTable::backstopTicks("video")` = 300 x 50 ms = 15 s, then calls
`m_media->abort()` and `finishHarvest({}, true)`).

The condition: `pendingStop` is cleared on the async leg only inside
`QtMediaSource::Impl::harvest()` (`client/capture/QtMediaSource.cpp:447`),
which the `recorderStateChanged(StoppedState)` (:395) and
`actualLocationChanged` (:400) callbacks are the only callers of. When the
recorder reaches `StoppedState` and no callback runs `harvest()` past its
`if (harvested) return;` guard (:449-450 - it early-returns *before*
`pendingStop = false`), the park never resolves: `stopVideo` has already
returned `false` with `pendingStop() == true`, so the session sits in
`saving`, every tick sees `pendingStop()` still true, and at tick 300 the
backstop aborts a recording the muxer had already finalized - `abort()`
deletes the finished clip (`abort()` removes `actualLocation`, `path` and
`tempPath`) - and the take is dropped with `timedOut=1`.

## The test (executes the path, no source-text QVERIFY)

`client/tests/tst_capture_video.cpp` gains `stoppedClipWithUnresolvedParkMustStillCommit`
(+169 lines, test file only; production code untouched). It drives the real
`CaptureSession::stopVideo` -> saving tick -> backstop with a test-local
`SilentlyFinalizedSource` that reproduces the exact device order: `stop()`
parks (outcome 2), the recorder reaches `StoppedState` with the muxer's clip
file final on disk, and no callback resolves the park - `takePending()`
refuses while parked, exactly as the real source does. The test requires the
finalized take to be delivered and committed; on current code the take is
ridden to the backstop, aborted, and deleted.

Build: Qt 6.11.1 gcc_arm64 kit (`~/Qt/6.11.1/gcc_arm64`), Ninja, offscreen -
configure + `tst_capture_video` target build clean (360/360). This is the
same Spark cross-check kit the phone-open-video 01-fix report used.

Red run (the new test alone, and full suite: 33 passed, 1 failed - the
pre-existing pins are untouched and green):

```
FAIL!  : TstCaptureVideo::stoppedClipWithUnresolvedParkMustStillCommit() 'h.index.listVisible().size() == 1' returned FALSE. (pendingStop() stayed true after the recorder reached StoppedState: no StoppedState/actualLocationChanged callback ran QtMediaSource::Impl::harvest() (the only code that clears the park on the async leg; its `harvested` guard early-returns before clearing it), so the session rode the 300-tick saving backstop into abort() and dropped a finished recording - capture take lost kind=video timedOut=1)
   Loc: [/tmp/opencode/wt-video-save-root/client/tests/tst_capture_video.cpp(908)]
Totals: 33 passed, 1 failed, 0 skipped, 0 blacklisted, 101058ms
```

Diff scope: `git status --porcelain` in the worktree shows exactly
`M client/tests/tst_capture_video.cpp`. The change is left uncommitted on
`fix/video-imagereader-0629` per the fences.
FLEET_DONE
