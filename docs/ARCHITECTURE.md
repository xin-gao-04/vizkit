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

## Adding a component

A new Fluent control belongs under `widgets/fluent`. Add its public header
and source to the [Fluent target](../widgets/fluent/CMakeLists.txt) and register
its Gallery example in [GalleryPages.cpp](../widgets/fluent/examples/GalleryPages.cpp).
Controls and charts can share the existing theme tokens and painting helpers.

For a widget with its own data model and host API, follow the topology and
OrbitTrace layout. Keep public headers in `include/vizkit/<name>/` and
implementation in `src/`, define the library with `vizkit_add_widget`, and add
its name to the component list in [widgets/CMakeLists.txt](../widgets/CMakeLists.txt).
CMake exposes a `vizkit::<name>` target and discovers the component's
`examples/`, `tests/` and `benchmarks/` directories when enabled.
