# OrbitTrace usage

`vizkit::orbittrace::TrajectoryCanvas` is a Qt Widgets viewport for live
3D trajectories. It uses QPainter and ships with a toolbar and track legend.
Link `vizkit::orbittrace` and add the widget to a host layout.

```cpp
#include <vizkit/orbittrace/TrajectoryCanvas.h>

using vizkit::orbittrace::TrajectoryCanvas;

auto* canvas = new TrajectoryCanvas(parent);
layout->addWidget(canvas);
canvas->setLabReference({10.0, 20.0, 100.0});
canvas->setTrackStyle(0, QStringLiteral("Track A"), QColor("#63dfdf"));

// Submit each measurement on the GUI thread.
const bool accepted = canvas->appendTrackSample(
    0, {elapsedSeconds, QVector3D(eastMeters, northMeters, upMeters)});
```

| Input | Units and contract |
| --- | --- |
| Track index | Nonnegative integer. Samples create a track on demand. `appendLabSample` appends to track 0. |
| `MotionSample::time` | Finite elapsed seconds, starting at zero or later. Times must strictly increase within each track. Uneven sample intervals are supported. Readouts round to milliseconds and speed calculations use the original times. |
| `MotionSample::position` | Finite local X, Y and Z in meters. With a reference, X points east, Y north and Z up. |
| `GeographicFrame` | Optional shared longitude and latitude in decimal degrees, and altitude in meters. Use one altitude datum for the reference and data. Longitude must be within 180 degrees and latitude must be strictly within +/-89.999999 degrees. |
| `appendTrackSample` return value | `true` on acceptance. Invalid inputs, repeated or earlier timestamps, explicitly finished tracks, and direct calls from a worker thread return `false`. |

The reference applies a local equirectangular approximation. The axes and
readout show longitude and latitude to six decimal places, and the reported
altitude is reference altitude plus local Z. Data remains in local meters.

## Track lifecycle and selection

- `setTrackStyle(id, name, color)` accepts styling before or after the
  first sample. An empty name or invalid color selects the built-in default
  for that field. The name appears in the legend, end label and readouts.
- Click a legend entry or call `setTrackVisible(id, visible)` to show or
  hide a track. The hidden track continues to accept data and disappears from
  the visible fit, selection and readout. `isTrackVisible(id)` reports its
  state. An unknown ID yields `false` from these calls.
- The live endpoint stays at the last accepted sample. After two seconds
  without an accepted sample, a GUI timer marks the track idle and draws its
  end marker. A new accepted sample clears that marker. `finishTrack(id)`
  applies the end marker immediately and closes the ID to further samples.
- `removeTrack(id)` removes that track and its legend entry, and lets you
  reuse the ID. `clearSamples()` clears all records and selection, retaining
  the reference, theme and view orientation.
- Pick a point in the viewport or call `selectSample(id, index)` to pin a
  retained sample's readout while the track continues to grow. Click empty
  space to return to the latest visible readout. `selectedSampleText()`
  returns the pinned readout. `time()` reports the largest time across
  retained tracks and `labSampleCount()` counts samples across all tracks.

## Speed and dense data

A point's speed is the 3D distance from its previous sample divided by the
original time difference, in meters per second. The first sample has no
speed. Repeated positions at new timestamps yield zero. The calculated speed
stays with the record if its predecessor ages out.

Speed coloring maps the speed at a segment's destination from blue through
teal to orange. Visible tracks share a scale from zero to their maximum
retained speed. Legend and endpoint colors still identify each track.
Toggle the option in the toolbar or call `setSpeedColoring(false)` for
track-colored lines.

`setSampleSpacing(pixels)` controls projected spacing in Qt logical pixels.
The default is 3. Set 0 to draw all retained samples. The first and current
endpoints are preserved, and visible changes in direction can add vertices.
Rotation, zoom and viewport resize recalculate the displayed vertices.
`displayVertexCount(id)` returns the rendered vertex count for the current view.

By default, all samples are retained. `setHistoryDuration(seconds)` keeps
each track's own trailing time window based on its latest sample. Set 0 to
resume accumulating full history from the current retained points. Idle and
finished tracks keep their last window. Samples are stored in blocks of 128
and fully expired blocks are released. Picking examines retained original
samples. Index 0 refers to the oldest retained sample for the track. A pinned
selection follows its record until that record expires.

## View and threading

Use `setTheme(TrajectoryTheme::Dark)` or `setTheme(TrajectoryTheme::Light)`
and `setControlsVisible(false)` if the host supplies its own controls.
The example accepts `--light` for normal playback. Left-drag rotates,
right-drag pans and the wheel zooms around the pointer. Use `resetCamera()`
or `setView(ViewMode::Perspective)` and the other modes for side and
orthographic views. `setRangeLocked(true)` freezes the reference center and
coordinate scale when data is visible. `fitVisibleTracks()` unlocks and
refits to retained visible data, resets pan and zoom, and keeps orientation.

Create the widget and call its methods on the GUI thread. If a worker
collects samples, deliver them using a Qt queued signal or invocation
connected to a GUI-thread receiver. Keep the timestamps ordered per track
through that handoff.

## Example

Normal playback feeds two synthetic parabolas at 1,000 samples per second
per track, in batches roughly every 40 ms. Track B begins two seconds after
Track A and each lasts eight seconds. The example's `--capture-frames`
mode uses three separate synthetic paths, an index-driven camera gesture,
speed and track color phases, and a pinned sample. The rendering clock
is derived from the frame index. Use `--snapshot <file>` for one offscreen
image after the normal playback ends.
