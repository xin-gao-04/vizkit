# Integration

## Plug in a source

1. Implement vizkit::topology::INetworkSource with start(INetworkSink*) and
   stop(). Serialize lifecycle calls and callbacks.
2. Convert incoming data to a heap-allocated RawNetworkPacket. Use a stable
   network name and node IDs across updates. Choose a type alias from the
   [type table](topology.md#topology-aliases-and-layouts).
   Populate the link endpoints with node and interface indices in this packet.
3. Call sink->onReceive(*packet) synchronously. The source owns the packet
   and keeps it valid during the callback. NetworkReceiver converts it to an
   immutable section before the call returns.
4. Give NetworkReceiver a thread-safe time callback in the same units and
   time domain as joinTime and leaveTime. Choose the expected publish period
   and number of stale periods so quiet networks age out as intended.
5. Pass the source to TopologyWidget and call start() on the GUI thread.
   Supply the optional period callback when the source has an adjustable period.
   The source must outlive the widget. Its stop() must wait for callbacks to finish.

Each raw packet holds up to 128 nodes. A new packet with the same network
name replaces that network's snapshot. The 2,048-node UI stress fixture
parses several valid packets and assembles their parsed nodes and links
into one tree for layout and interaction checks.

A source with measured link loads can call
`sink->onReceiveWithLinkLoads(*packet, {values, count})`. The borrowed array
follows packet link order and uses values from 0 to 100. Use -1 or omit
trailing entries for unknown values. Keep the array valid until the call returns.

For a host that already has its own snapshot lifecycle, <vizkit/topology/DisplayGraph.h>
also exposes adapt(source, mapper). The mapper returns a DisplayGraph with
stable node and edge IDs and optional endpoint port IDs. The helper validates
IDs, endpoints, status, load and position, and returns field-specific issues
on failure. DisplayGraph and Layout are usable independently of the packet
source. Link a host to vizkit::topology to use the model.

## Embed the effects

Link vizkit::topology with C++14 and Qt 5.12 Widgets.
Keep an EffectLayer and a HeatField per view.
Call their methods on the GUI thread with scene-space positions and paths.

- Set node glow with setHalo(nodeId, {center, radius, percent}). Use a
  negative percentage to hide a halo.
- Set a flow with setFlow(edgeId, {path, phaseOffsetMs, reverse}).
  Update the cached path when its geometry changes.
- Set heat with HeatField::setNode or HeatField::setLink using scores from 0
  to 1. Paint it in drawBackground. Heat is independent of playback time.
- Paint EffectLayer in drawForeground with the visible scene rectangle and
  playhead in milliseconds. Pass the Halos and Flows flags to control
  the two effects independently.
- Remove stale effect entries when their scene objects are removed.
  Moving a node also updates its connected paths.

EffectLayer caches halo brushes and flattened flow paths. Painting skips
out-of-view geometry, and markers move by arc length along the cache.
`flowUpdateRegion` maps animated paths to logical viewport pixels so an
animation timer can repaint their union. The topology view's render rate
counts completed viewport paints.
Heat combines contributions using a maximum. Each tile tracks the contributors
that can affect it. A local change recomputes the old and new footprints using
their tile contributors, and a padded raster keeps sample positions stable
during small moves at the edge of the field. Larger extent changes can resize
the field and rebuild the tile index.
