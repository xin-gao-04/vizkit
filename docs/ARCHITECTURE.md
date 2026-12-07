# VizKit architecture

The libraries expose Qt Widgets through C++14 headers in the `vizkit`
namespace. Link `vizkit::topology`, `vizkit::orbittrace`, or `vizkit::fluent`
from your host target. The demos use generated data and can render offscreen.

## Network topology

```mermaid
flowchart LR
    A["Host source or simulator"] --> B["NetworkReceiver parses and classifies packets"]
    B --> C["SnapshotBuffer publishes immutable sections"]
    C --> D["GUI render timer reads latest snapshot"]
    D --> E["TopologyWidget lays out nodes and links"]
    E --> F["Heat field, scene, glow and flow"]
```

The source supplies one named network per callback. The receiver builds the
combined snapshot and swaps the front and back slots. The GUI can hold a
previous snapshot while the writer publishes another. The source has its own
cadence and the GUI uses a separate timer for rendering. The view keeps
stable node positions during data updates and invalidates effects when
underlying geometry changes.

See the [type table](topology.md) and [source contract](topology-integration.md).

## OrbitTrace

```mermaid
flowchart LR
    A["Host provides time and XYZ"] --> B["TrajectoryCanvas validates per track"]
    B --> C["Sample history stores coordinates and speeds"]
    C --> D["Visible bounds and camera project points"]
    D --> E["QPainter draws paths, markers and readouts"]
    C --> F["Picking resolves a retained original sample"]
```

OrbitTrace stores an independent time series per track. QPainter draws the
projected paths and axes on a QWidget. The projection can thin dense display
vertices while preserving retained records for selection. A GUI timer marks
a track idle after two seconds without an accepted sample. Host calls and
drawing run on the GUI thread.

See the [OrbitTrace host guide](orbittrace.md).

## Fluent

`vizkit::fluent` provides a shared token, painting, popup and motion foundation
for Qt Widgets. The Gallery uses the library's NavigationView and creates
examples through a component registry. [Fluent architecture and host APIs](fluent.md)
