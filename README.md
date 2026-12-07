# VizKit

**VizKit** is an MIT-licensed collection of Qt Widgets components written in C++14 for Qt 5.12. Each component has a public CMake target and owns its implementation, examples and tests.

| Widget | CMake target | Demo | What it does |
| --- | --- | --- | --- |
| Network topology | `vizkit::topology` | `VizKitTopologyDemo` | Renders several named networks (star, mesh, ring, bus, tree, point-to-point, custom) from a stream of packets, with directed links, a background heat map, node glow and flow animation. |
| OrbitTrace | `vizkit::orbittrace` | `VizKitOrbitTraceDemo` | A 3D trajectory widget: several live tracks, speed coloring, dense-sample thinning, sample picking, light and dark themes. |
| Fluent | `vizkit::fluent` | `VizKitFluentGallery`, `VizKitFluentQuickStart` | Fluent 2-inspired Qt Widgets with inputs, collections, charts, navigation, layout, popups, and a searchable 59-page Gallery. |

All demo data is generated locally and fictional. New widgets follow the [component guide](docs/adding-a-component.md).

## Fluent 2

`vizkit::fluent` brings inputs, data collections, navigation, and feedback together in a Fluent 2-inspired Qt Widgets library with shared typography, spacing, and color tokens. The Charts category includes line, realtime trend, area, bar, scatter, pie, and sparkline widgets. Explore the controls with fictional data in the searchable `VizKitFluentGallery`, and switch between light and dark themes or cycle the accent colors live. [Fluent host guide](docs/fluent.md)

<table>
<tr>
<td><img src="docs/assets/fluent-tour-home.gif" width="420" alt="Gallery Home, category navigation, and search"><br><strong>Home and search</strong> · Browse a category and open a search result.</td>
<td><img src="docs/assets/fluent-tour-collections.gif" width="420" alt="DataGrid row selection and TreeView branch expansion"><br><strong>Collections</strong> · Select a row and expand a branch.</td>
</tr>
<tr>
<td><img src="docs/assets/fluent-tour-inputs.gif" width="420" alt="TextInput, ComboBox dropdown, and AutoComplete filtering"><br><strong>Inputs</strong> · Open a dropdown and type to filter suggestions.</td>
<td><img src="docs/assets/fluent-tour-dialogs.gif" width="420" alt="Gallery flyout, InfoBar messages, and CommandBar"><br><strong>Feedback and commands</strong> · Flyout, InfoBar, and CommandBar.</td>
</tr>
<tr>
<td><img src="docs/assets/fluent-tour-charts-line.gif" width="420" alt="Line chart zoom and streaming Realtime Trend chart"><br><strong>Line and Realtime Trend</strong> · Zoom into readings and watch live samples.</td>
<td><img src="docs/assets/fluent-tour-charts-more.gif" width="420" alt="Area, bar, scatter, pie, donut, and sparkline examples"><br><strong>More charts</strong> · Area, bar, scatter, pie and donut, and sparkline.</td>
</tr>
<tr>
<td><img src="docs/assets/fluent-tour-theme.gif" width="420" alt="Gallery Home changes from light to dark with violet and teal accents"><br><strong>Theme and accent</strong> · Switch to dark and cycle accent colors on Home.</td>
<td><img src="docs/assets/fluent-tour-log-console.gif" width="420" alt="FluentLogConsole streams logs, filters by level, and jumps between matches"><br><strong>FluentLogConsole</strong> · Stream logs, filter levels, and jump between matches.</td>
</tr>
<tr>
<td><img src="docs/assets/fluent-tour-unit-inputs.gif" width="420" alt="Unit selector, range handles, and a property editor with units"><br><strong>Unit inputs</strong> · Switch units, move range handles, and edit a property.</td>
<td><img src="docs/assets/fluent-tour-window-chrome.gif" width="420" alt="Fluent title and status bars show search feedback and sync progress"><br><strong>Window chrome</strong> · Search from the title bar and switch progress modes.</td>
</tr>
<tr>
<td><img src="docs/assets/fluent-tour-timeline.gif" width="420" alt="FluentPlaybackClock advances and scrubs the FluentTimeline playhead"><br><strong>FluentTimeline</strong> · Play, scrub, and pause with FluentPlaybackClock.</td>
<td><img src="docs/assets/fluent-tour-dock.gif" width="420" alt="A FluentDockManager panel floats, docks, and joins the document tabs"><br><strong>FluentDockManager</strong> · Float, dock, and tab a work panel.</td>
</tr>
</table>

## Network topology

![Network topology demo](docs/assets/topology.gif)

The 1080p preview holds one snapshot of seven networks steady while the flow markers travel along their links in a ten-second loop.

- **Topology types** are recognised from a network type string (case-insensitive aliases in one central table) and inferred from the link structure when the string is empty or unknown. A declared/inferred mismatch is reported as a warning.
- **Stable layouts** per type (hub-centred star, cyclic ring, path-ordered bus, layered tree, ...). Existing nodes keep their positions when other nodes join or leave.
- **Multiple networks** at once in an "All" view, with a selector to focus one network. Stale networks age out.
- **Double-buffered snapshots.** A source thread parses each packet into an immutable snapshot and swaps it in under a very short lock. The GUI renders from the latest snapshot on its own fixed timer, so the render rate does not depend on the receive rate and the renderer never blocks on a receive.
- **Effects**: one continuous heat field (nodes and whole links are accumulated first, then colourised), node glow and a flow animation, each with an independent toggle. Direction arrows, bidirectional pairs and link multiplicity are drawn.
- **Pluggable source**: implement `INetworkSource` and call `onReceive` from your transport thread. A simulated publisher is included.

Details: [topology types and aliases](docs/topology.md), [source integration](docs/topology-integration.md).

## OrbitTrace

![OrbitTrace demo](docs/assets/orbittrace.gif)

- Several tracks share one reference frame; submit samples with `appendTrackSample(trackIndex, sample)` from the GUI thread.
- Per-track visibility, end-of-track marker, speed coloring with a shared color scale, selectable samples with a readout, light and dark themes.
- Dense sampling is thinned by screen distance while the full history is kept.

Details: [OrbitTrace host guide](docs/orbittrace.md).

## Architecture

```mermaid
flowchart TB
    subgraph topology["vizkit::topology"]
        S["INetworkSource (simulator or your transport)"] --> R["Receiver: parse, classify, aggregate"]
        R --> B["Double buffer: immutable snapshots"]
        B --> W["TopologyWidget (fixed render timer)"]
        W --> E["Layout, heat field, glow, flow"]
    end
    subgraph orbittrace["vizkit::orbittrace"]
        H["Host measurements"] --> T["TrajectoryCanvas: appendTrackSample"]
        T --> M["Motion: validation, speed, thinning"]
        M --> V["3D view, legend, readouts"]
    end
```

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for more.

## Fluent Gallery

`VizKitFluentGallery` opens the component catalog with collapsible navigation.
Press Ctrl+F to search and Enter to open the first match. The Settings entry
controls reduced motion.
Run `VizKitFluentGallery.exe --smoke <directory>` to capture the pages and
interactive surfaces offscreen in both themes, or run
`VizKitFluentGallery.exe --demo-tour <directory>` to capture the window tour
offscreen as numbered PNG frames at 12 fps. Add `--tour-clip <name>` to record one clip
(`home`, `collections`, `inputs`, `dialogs`, `charts-line`, `charts-more`, `theme`,
`log-console`, `unit-inputs`, `window-chrome`, `timeline`, or `dock`).
The QuickStart executable shows a small host window with a text input and a live theme toggle.
[Light preview](docs/assets/fluent-gallery-light.png) · [Dark preview](docs/assets/fluent-gallery-dark.png)

## Build and test

Requirements: Windows x64, MSVC (Visual Studio 2017 or later Build Tools), Qt 5.12 (MSVC x64 kit, Widgets and Test), CMake 3.16 or later.

```bat
set QT_ROOT=<path to your Qt 5.12 msvc x64 kit>
Build-and-Test.cmd
```

The script finds the MSVC environment, configures a Release build in `build\` and runs CTest. The tests include offscreen runs of the enabled demos. Add `--bench` to run the topology effects and OrbitTrace history benchmarks. Demo executables are under `build\bin`.

The Topology and OrbitTrace demos can write animation frames without a visible window:

```bat
VizKitTopologyDemo.exe --capture-frames frames 96 12
VizKitOrbitTraceDemo.exe --capture-frames frames 96 12
```

The topology capture updates its simulated network state every half second and
samples the moving flow markers at the requested frame rate. The resulting PNG
sequences can be encoded with ffmpeg.

## Using VizKit in your project

```cmake
add_subdirectory(vizkit)
target_link_libraries(my_app PRIVATE vizkit::topology vizkit::orbittrace)
```

```cpp
#include <vizkit/orbittrace/TrajectoryCanvas.h>

auto* canvas = new vizkit::orbittrace::TrajectoryCanvas(parent);
canvas->appendTrackSample(0, sample);   // GUI thread
```

The components are enabled by default. Set `VIZKIT_COMPONENT_TOPOLOGY`,
`VIZKIT_COMPONENT_ORBITTRACE`, or `VIZKIT_COMPONENT_FLUENT` to `OFF` before
`add_subdirectory` to omit a component.
Standalone builds enable demos and tests by default. Embedded builds opt in with
`VIZKIT_BUILD_EXAMPLES` and `VIZKIT_BUILD_TESTS`.
Hosts enabling tests should call `enable_testing()` in their top-level CMake file.

## Status

Verified on Windows with Qt 5.12.9 and MSVC x64 (offscreen). Other platforms and compilers are untested.

## License

[MIT](LICENSE)
