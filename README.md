# VizKit

**VizKit** is an MIT-licensed collection of Qt Widgets components written in C++14 for Qt 5.12. Each component has a public CMake target and owns its implementation, examples and tests.

| Widget | CMake target | Demo | What it does |
| --- | --- | --- | --- |
| Network topology | `vizkit::topology` | `VizKitTopologyDemo` | Renders several named networks (star, mesh, ring, bus, tree, point-to-point, custom) from a stream of packets, with directed links, a background heat map, node glow and flow animation. |
| OrbitTrace | `vizkit::orbittrace` | `VizKitOrbitTraceDemo` | A 3D trajectory widget: several live tracks, speed coloring, dense-sample thinning, sample picking, light and dark themes. |

All demo data is generated locally and fictional. New widgets follow the [component guide](docs/adding-a-component.md).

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

## Build and test

Requirements: Windows x64, MSVC (Visual Studio 2017 or later Build Tools), Qt 5.12 (MSVC x64 kit, Widgets and Test), CMake 3.16 or later.

```bat
set QT_ROOT=<path to your Qt 5.12 msvc x64 kit>
Build-and-Test.cmd
```

The script finds the MSVC environment, configures a Release build in `build\` and runs CTest. The tests include offscreen runs of the enabled demos. Add `--bench` to run the topology effects and OrbitTrace history benchmarks. Demo executables are under `build\bin`.

Both demos can write animation frames without a visible window:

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

Both libraries are enabled by default. Set `VIZKIT_COMPONENT_TOPOLOGY` or
`VIZKIT_COMPONENT_ORBITTRACE` to `OFF` before `add_subdirectory` to omit that component.
Standalone builds enable demos and tests by default. Embedded builds opt in with
`VIZKIT_BUILD_EXAMPLES` and `VIZKIT_BUILD_TESTS`.
Hosts enabling tests should call `enable_testing()` in their top-level CMake file.

## Status

Verified on Windows with Qt 5.12.9 and MSVC x64 (offscreen). Other platforms and compilers are untested.

## License

[MIT](LICENSE)
