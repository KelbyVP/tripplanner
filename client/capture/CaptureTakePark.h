#pragma once

// The record/stop decision, with no camera and no recorder. QtMediaSource
// asks this before it touches the file. A ctest run can execute every line.

// A Stopped signal finishes the take when this returns true.
// A second Stopped after a finished take is ignored.
// A stop that is still parked finishes even if an earlier harvest already
// set the harvested flag. Leaving that parked is how the session waits
// until the 15 s backstop deletes the clip.
bool finishParkedTake(bool alreadyHarvested, bool stopIsParked);
