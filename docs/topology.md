# Network topology

## Input and snapshots

RawNetworkPacket contains a network name, a topology type string, an optional
hub node index, and arrays with room for 128 nodes and 3072 directed links.
Allocate it on the heap. Each RawNode has an integer ID, device name, kind,
online window, and up to eight named interfaces with addresses. A RawEndpoint
refers to a node and interface by their zero-based positions in the packet.
An interface index of -1 indicates a node-level endpoint. A hub index of -1
means no hub was supplied. Endpoint indices only have meaning within a packet.

Parsing clamps counts, bounds each text read, maps invalid kind codes to
Unknown, and skips invalid endpoints and self-links. Valid node IDs are
stable across packet reorderings. A node with ID 0 can use its nonempty name
as its ID. The first occurrence of a node supplies its display metadata.
Repeated node IDs and interface identities merge, with an online occurrence
taking precedence for status. Join time is inclusive, leave time is exclusive,
and zero leave time leaves the interval open. Negative or nonfinite window
values are offline. An invalid observation time falls back to zero.

A Network contains the validated display shape, interface pairs and activity
for each directed route, topology classification and warnings, and its
version and expiration. Identical directed interface pairs count once.
Different interface pairs between the same two nodes raise multiplicity.
The renderer combines opposite routes on one cable while preserving both
arrowheads and their independent active states. A route uses the highest
valid load reported for its interface pairs. An online node uses the
highest measured load of its active routes. Missing measurements appear
as `Load n/a`. The demo source supplies reproducible synthetic measurements.

A NetworkSnapshot holds the aggregate version, observation time, and a map
of shared immutable Network sections keyed by the original name bytes.
Refreshing one name replaces its section and retains the others. Expiration
uses steady time, measured from receipt, with a lifetime of the source
period times the configured stale-period count. Readers filter expired
sections even when packets stop arriving.

## Thread and rendering contracts

The source serializes callbacks. The single writer builds a replacement
snapshot on the back slot, then swaps the front index under a mutex.
Readers copy a shared pointer under that mutex and can keep it after later
publishes. The GUI uses a try-lock so a busy handoff can defer acquisition
until the next tick. Widget and scene work stays on the GUI thread.
Call stop and wait for callbacks to end before destroying the sink.

The Qt timer ticks independently of source updates. Each tick can apply
new graph data and advances the animation clock while playing. Pause freezes
the playhead while the app can still receive data and process input.
Glow, flow, and heat have independent switches. The background holds the heat
field, the scene holds devices and links, and the foreground paints glow and
flow. Dragging a node updates its position and connected paths and retains
the edited position on later snapshots. The picker toggles between one
section and a tiled All view.

The offscreen capture uses seed 42, publishes all seven sections for every
image, and sets the playhead to floor(frameIndex * 1000 / fps) milliseconds.
The simulated step changes every 500 ms, so node membership and online
status vary alongside version-driven heat and animated flow.

## Topology aliases and layouts

NetworkTopology.cpp contains the alias and label table. Matching folds case
and ignores whitespace, hyphens, and underscores. The table lists Chinese aliases as Unicode code points. The source uses
Unicode escapes for their UTF-8 strings.

| Type | English aliases | Additional aliases (escaped) | Layout |
| --- | --- | --- | --- |
| Star | star, hub | U+661F U+578B, U+661F U+5F62 | Hub centered, other nodes on a circle |
| Mesh | mesh, full mesh, fullmesh | U+7F51 U+72B6, U+7F51 U+683C, U+5168 U+8FDE U+63A5 | Circular placement |
| Ring | ring | U+73AF U+5F62, U+73AF U+578B | Circle in cycle order |
| Bus | bus, line, chain | U+603B U+7EBF, U+94FE U+5F0F | Horizontal line in path order |
| Tree | tree, hierarchical | U+6811 U+5F62, U+6811 U+72B6, U+5C42 U+6B21 | Breadth-first layers from the root |
| Point-to-point | p2p, pointtopoint, point to point | U+70B9 U+5BF9 U+70B9 | Two nodes side by side |
| Custom | Empty string or any unrecognized value | Label U+81EA U+5B9A U+4E49 | Grid when inference also yields Custom |

Inference considers undirected adjacency with opposite directions and
multiple interface pairs collapsed. Two nodes infer Point-to-point. For
connected graphs of three or more nodes, the checks in order are Star,
Ring, Bus, Tree, and Mesh. Mesh requires at least two thirds of the
possible undirected pairs. Other cases infer Custom. A recognized
declaration controls the layout and warns if it disagrees with inference.
Blank or unfamiliar declarations use the inferred type. Star views warn
if the hub is missing or a directed route bypasses it. The fallback hub
is the highest-degree node, with stable ID order resolving ties.

Add a new spelling to the applicable alias row. Use the Custom fallback
for a source-specific name whose shape can be inferred. For a genuinely new
layout, add a type, its label and aliases, placement rules in widgets/topology/src/Layout.cpp,
and a classification and layout case in widgets/topology/tests/layout_tests.cpp.

## Sources and validation

See [Topology integration](topology-integration.md) for source and renderer adapters.
The Windows build and CTest run the term guard. It hashes case-folded
source identifiers and short phrases and checks them against the list of
retired identifiers stored as SHA-256 digests.
