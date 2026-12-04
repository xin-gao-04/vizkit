# Embed OrbitTrace in a Qt host

Link `vizkit::orbittrace` and include
`<vizkit/orbittrace/TrajectoryCanvas.h>`. Create a
`vizkit::orbittrace::TrajectoryCanvas` in the GUI thread and add it to your
layout. Submit one sample per measurement with `appendTrackSample`.

```cpp
#include <vizkit/orbittrace/TrajectoryCanvas.h>

// In the host, with layout and parent supplied by the surrounding widget.
auto* canvas = new vizkit::orbittrace::TrajectoryCanvas(parent);
layout->addWidget(canvas);
canvas->setLabReference({10.0, 20.0, 100.0});
canvas->setTrackStyle(0, QStringLiteral("Track A"));
canvas->appendTrackSample(0, {0.0, QVector3D(0.0f, 0.0f, 0.0f)});
```

Queue data from worker threads to the GUI thread. See the
[complete usage guide](../../docs/orbittrace.md) for units, lifecycle,
visibility, speed coloring, history retention, and camera controls.
